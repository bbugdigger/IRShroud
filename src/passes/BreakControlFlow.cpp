#include <passes/BreakControlFlow.h>
#include <core/IRShroudMetaData.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/NoFolder.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/TargetParser/Triple.h>
#include <llvm/Transforms/Utils/Cloning.h>

using namespace llvm;

// ============================================================================
// Architecture-specific constants and stubs
// ============================================================================

// --- AArch64 ---
static constexpr size_t AArch64InstSize = 4;
static constexpr size_t AArch64FunctionAlignment = 0x20;

static constexpr std::array<std::array<uint8_t, AArch64InstSize>, 4>
    AArch64NopInsts = {{
        {0x1F, 0x20, 0x03, 0xD5}, // nop
        {0xE0, 0x03, 0x00, 0xAA}, // mov x0, x0
        {0x42, 0x00, 0xC2, 0x93}, // ror x2, x2, #0
        {0xF4, 0x03, 0x14, 0xAA}, // mov x20, x20
    }};

// Breaking stub that confuses disassemblers
static const uint8_t AArch64AsmBreakingStub[] = {
    0x10, 0x00, 0x00, 0x10, // adr x16, #0
    0x20, 0x0C, 0x40, 0xF9, // ldr x0, [x1, #24]
    0x41, 0x00, 0x00, 0x58, // ldr x1, =0x10
    0x20, 0x02, 0x3F, 0xD6, // blr x1
    0x41, 0x00, 0x00, 0x58, // ldr x1, =0x30
    0x60, 0x06, 0x3F, 0xD6, // blr x3
    0xF1, 0xFF, 0xF2, 0xA2, // junk bytes
    0xF8, 0xFF, 0xE2, 0xC2  // junk bytes
};

// --- ARM/Thumb ---
static constexpr size_t ARMInstSize = 4;
static constexpr size_t ARMFunctionAlignment = 0x10;

static constexpr std::array<std::array<uint8_t, ARMInstSize>, 4> ARMNopInsts = {
    {
        {0x00, 0xF0, 0x20, 0xE3}, // nop
        {0xA0, 0xF0, 0x21, 0xE3}, // mov r0, r0
        {0x00, 0x20, 0x82, 0xE3}, // orr r2, r2, #0
        {0x02, 0x20, 0xA0, 0xE1}, // mov r2, r2
    }};

static const uint8_t ARMAsmBreakingStub[] = {
    0x01, 0xA1,             // add r1, pc, #4
    0x0F, 0x68,             // ldr r0, [r1, #0x0F]
    0x09, 0x49,             // ldr r1, =#<addr>
    0x08, 0x47,             // bx  r1
    0x11, 0x49,             // ldr r1, =#<addr>
    0x18, 0x47,             // bx  r3
    0xF0, 0xFF, 0xF0, 0xE7, // junk bytes
    0xFE, 0xFF, 0xFF, 0xE7, // junk bytes
    // Pad with NOPs
    0x00, 0xBF, 0x00, 0xBF, 0x00, 0xBF, 0x00, 0xBF, 0x00, 0xBF, 0x00, 0xBF};

// --- x86_64 ---
static constexpr size_t X86_64InstSize = 1; // Variable, but we use 1 for NOPs
static constexpr size_t X86_64FunctionAlignment = 0x10;

static constexpr std::array<std::array<uint8_t, 4>, 4> X86_64NopInsts = {{
    {0x90, 0x90, 0x90, 0x90},             // 4x nop
    {0x0F, 0x1F, 0x40, 0x00},             // nop dword ptr [rax]
    {0x66, 0x0F, 0x1F, 0x00},             // nop word ptr [rax]
    {0x0F, 0x1F, 0x00, 0x90},             // nop dword ptr [rax] + nop
}};

// x86_64 breaking stub - confusing sequence of instructions (must be 16-byte aligned)
static const uint8_t X86_64AsmBreakingStub[] = {
    // Confusing prefix bytes and partial instructions
    0x48, 0x8D, 0x05, 0x00, 0x00, 0x00, 0x00, // lea rax, [rip+0]
    0xEB, 0x04,                               // jmp +4
    0xF0, 0xFF, 0xCC, 0xCC,                   // junk (lock prefix + garbage)
    0x90, 0x90, 0x90,                         // nop nop nop (pad to 16 bytes)
};

// ============================================================================
// Helper functions
// ============================================================================

/// Check if an attribute is an ABI parameter attribute that needs to be copied
static bool IsABIAttribute(Attribute::AttrKind K)
{
    switch (K)
    {
    case Attribute::ByRef:
    case Attribute::ByVal:
    case Attribute::InAlloca:
    case Attribute::InReg:
    case Attribute::Preallocated:
    case Attribute::Returned:
    case Attribute::SExt:
    case Attribute::StackAlignment:
    case Attribute::StructRet:
    case Attribute::SwiftAsync:
    case Attribute::SwiftError:
    case Attribute::SwiftSelf:
    case Attribute::ZExt:
        return true;
    default:
        return false;
    }
}

/// Align a size to the given alignment
static size_t alignToSize(size_t size, size_t alignment)
{
    return (size + alignment - 1) & ~(alignment - 1);
}

// ============================================================================
// BreakControlFlow implementation
// ============================================================================

void BreakControlFlow::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    int iterations_count = options->Get("PassIterations");
    if (iterations_count == 0)
        iterations_count = 1;

    for (int i = 0; i < iterations_count; i++)
    {
        if (!ObfuscateFunction(f))
        {
            Logger::Warn("[BreakControlFlow] Failed to obfuscate function {}",
                         f.getName().str());
            break;
        }
    }
}

void BreakControlFlow::RegisterFromAnnotation(Function &f,
                                               IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

bool BreakControlFlow::ObfuscateFunction(Function &f)
{
    // Skip empty functions
    if (f.getInstructionCount() == 0)
        return false;

    // Skip variadic functions (complex calling conventions)
    if (f.isVarArg())
        return false;

    const Triple TT(f.getParent()->getTargetTriple());

    // Determine architecture-specific values
    size_t InstSize;
    size_t FunctionAlignment;
    const uint8_t *AsmBreakingStub;
    size_t AsmBreakingStubSize;
    const std::array<std::array<uint8_t, 4>, 4> *NopInsts;

    if (TT.isAArch64())
    {
        InstSize = AArch64InstSize;
        FunctionAlignment = AArch64FunctionAlignment;
        AsmBreakingStub = AArch64AsmBreakingStub;
        AsmBreakingStubSize = sizeof(AArch64AsmBreakingStub);
        NopInsts = reinterpret_cast<const std::array<std::array<uint8_t, 4>, 4>*>(&AArch64NopInsts);
    }
    else if (TT.isARM() || TT.isThumb())
    {
        InstSize = ARMInstSize;
        FunctionAlignment = ARMFunctionAlignment;
        AsmBreakingStub = ARMAsmBreakingStub;
        AsmBreakingStubSize = sizeof(ARMAsmBreakingStub);
        NopInsts = reinterpret_cast<const std::array<std::array<uint8_t, 4>, 4>*>(&ARMNopInsts);
    }
    else if (TT.isX86() && TT.isArch64Bit())
    {
        InstSize = 4; // We use 4-byte NOP sequences
        FunctionAlignment = X86_64FunctionAlignment;
        AsmBreakingStub = X86_64AsmBreakingStub;
        AsmBreakingStubSize = sizeof(X86_64AsmBreakingStub);
        NopInsts = &X86_64NopInsts;
    }
    else
    {
        Logger::Warn("[BreakControlFlow] Unsupported architecture: {}",
                     TT.getArchName().str());
        return false;
    }

    Logger::Info("[BreakControlFlow] Processing function: {}",
                 f.getName().str());

    // Clone the original function
    ValueToValueMapTy VMap;
    ClonedCodeInfo CCI;
    Function *ClonedF = CloneFunction(&f, VMap, &CCI);

    // Delete the original function body - we'll replace it with a trampoline
    f.deleteBody();

    Function &Trampoline = f;

    // Create the breaking stub buffer
    StringRef StubRef(reinterpret_cast<const char *>(AsmBreakingStub),
                      AsmBreakingStubSize);
    std::unique_ptr<MemoryBuffer> Insts = MemoryBuffer::getMemBufferCopy(StubRef);

    // Verify alignment
    if (Insts->getBufferSize() % FunctionAlignment != 0)
    {
        Logger::Error(
            "[BreakControlFlow] Bad alignment for assembly block ({} not "
            "divisible by {})",
            Insts->getBufferSize(), FunctionAlignment);
    }

    Constant *Prologue = nullptr;
    auto *Int8Ty = Type::getInt8Ty(f.getContext());
    size_t PrologueSize = 0;

    // Handle existing prologue data
    if (f.hasPrologueData())
    {
        if (auto *Data = dyn_cast<ConstantDataSequential>(f.getPrologueData()))
        {
            StringRef Raw = Data->getRawDataValues();
            StringRef BreakingBuffer = Insts->getBuffer();
            SmallVector<uint8_t> NewPrologue;

            NewPrologue.reserve(Raw.size() + Insts->getBufferSize());
            NewPrologue.append(BreakingBuffer.begin(), BreakingBuffer.end());
            NewPrologue.append(Raw.begin(), Raw.end());

            // Pad to alignment with random NOPs
            if (NewPrologue.size() % FunctionAlignment != 0)
            {
                const size_t Align = alignToSize(NewPrologue.size(), FunctionAlignment);
                const size_t Delta = Align - NewPrologue.size();

                if (Delta % InstSize != 0)
                {
                    Logger::Error("[BreakControlFlow] Bad alignment delta");
                }

                const size_t Num = Delta / InstSize;
                for (size_t Idx = 0; Idx < Num; ++Idx)
                {
                    const auto &NopInst = (*NopInsts)[Random::IntRanged<uint32_t>(
                        0, NopInsts->size() - 1)];
                    NewPrologue.append(NopInst.begin(), NopInst.end());
                }
            }

            PrologueSize = NewPrologue.size();
            Prologue = ConstantDataVector::get(f.getContext(), NewPrologue);
            f.setPrologueData(nullptr);
        }
    }
    else
    {
        PrologueSize = Insts->getBufferSize();
        Prologue = ConstantDataVector::getRaw(Insts->getBuffer(),
                                              Insts->getBufferSize(), Int8Ty);
    }

    if (!Prologue)
    {
        Logger::Error("[BreakControlFlow] Missing prologue in function {}",
                      demangle(f.getName().str()));
    }

    // Set the prologue on the cloned function
    ClonedF->setPrologueData(Prologue);
    ClonedF->setLinkage(GlobalValue::InternalLinkage);

    // Give the cloned function a unique name
    std::string ClonedName =
        "__bcfg_" + std::to_string(Random::UInt32()) + "_" + f.getName().str();
    ClonedF->setName(ClonedName);

    // Create the trampoline entry block
    BasicBlock *Entry =
        BasicBlock::Create(Trampoline.getContext(), "Entry", &Trampoline);
    IRBuilder<NoFolder> IRB(Entry);

    // Collect function arguments
    SmallVector<Value *> Args;
    for (auto &Arg : f.args())
        Args.push_back(&Arg);

    // Create stack variables for address computation
    // This helps obscure the actual target address
    AllocaInst *VarDst = IRB.CreateAlloca(IRB.getInt64Ty());
    AllocaInst *VarFAddr = IRB.CreateAlloca(IRB.getInt64Ty());

    // Store the cloned function address
    IRB.CreateStore(IRB.CreatePtrToInt(ClonedF, IRB.getInt64Ty()), VarFAddr,
                    /* volatile */ true);

    // Load and compute the target address with obfuscation
    LoadInst *LoadFAddr = IRB.CreateLoad(IRB.getInt64Ty(), VarFAddr);

    // Add zero (will be transformed by opaque predicate pass later)
    // This creates an opportunity for further obfuscation
    Value *OpaqueFAddr =
        IRB.CreateAdd(LoadFAddr, ConstantInt::get(IRB.getInt64Ty(), 0));

    // Calculate the actual entry point (after prologue)
    Value *DstAddr = IRB.CreateAdd(
        OpaqueFAddr, ConstantInt::get(IRB.getInt64Ty(), PrologueSize));

    // Store the computed address (volatile to prevent optimization)
    IRB.CreateStore(DstAddr, VarDst, /* volatile */ true);

    // Load the address back
    LoadInst *FAddr =
        IRB.CreateLoad(IRB.getInt64Ty(), VarDst, /* volatile */ true);

    // Convert integer address to function pointer
    FunctionType *FTy = ClonedF->getFunctionType();
    PointerType *FTyPtrTy = PointerType::getUnqual(FTy);
    Value *FuncPtr = IRB.CreateIntToPtr(FAddr, FTyPtrTy);

    // Create the indirect call
    CallInst *Call = IRB.CreateCall(FTy, FuncPtr, Args);

    // Copy ABI parameter attributes from the cloned function to the call site
    for (unsigned ArgNo = 0; ArgNo < ClonedF->arg_size(); ++ArgNo)
    {
        for (const Attribute &Attr :
             ClonedF->getAttributes().getParamAttrs(ArgNo))
        {
            if (IsABIAttribute(Attr.getKindAsEnum()))
            {
                Call->addParamAttr(ArgNo, Attr);
            }
        }
    }

    // Create the return instruction
    if (FTy->getReturnType()->isVoidTy())
    {
        IRB.CreateRetVoid();
    }
    else
    {
        IRB.CreateRet(Call);
    }

    // Clean up conflicting attributes on the trampoline
    Trampoline.removeFnAttr(Attribute::AlwaysInline);
    Trampoline.removeFnAttr(Attribute::InlineHint);
    Trampoline.removeFnAttr(Attribute::OptimizeNone);

    // Add required attributes
    Trampoline.addFnAttr(Attribute::OptimizeForSize);
    Trampoline.addFnAttr(Attribute::NoInline);

    return true;
}
