#include <passes/IndirectCall.h>
#include <core/IRShroudMetaData.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>

using namespace llvm;

// ============================================================================
// Helper functions
// ============================================================================

/// Generate a random share value that is aligned (lower 8 bits are zero)
/// This alignment helps avoid certain optimizations and provides better entropy
static uint32_t getRandomShareAligned()
{
    return Random::UInt32() & 0xFFFFFF00ULL;
}

// ============================================================================
// IndirectCall implementation
// ============================================================================

void IndirectCall::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    int iterations_count = options->Get("PassIterations");
    if (iterations_count == 0)
        iterations_count = 1;

    int chance = options->Get("IndirectCall.Chance");
    if (chance == 0)
        chance = 100; // Default: transform all calls

    for (int i = 0; i < iterations_count; i++)
    {
        if (!ObfuscateFunction(f, chance))
        {
            break;
        }
    }
}

void IndirectCall::RegisterFromAnnotation(Function &f,
                                          IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"IndirectCall.Chance", args->NextOrDefault(100)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

bool IndirectCall::ObfuscateFunction(Function &f, int chance)
{
    Module &M = *f.getParent();
    LLVMContext &Ctx = f.getContext();
    const DataLayout &DL = M.getDataLayout();

    // Get the pointer-sized integer type for this target
    Type *IntPtrTy = DL.getIntPtrType(Ctx);

    SmallVector<Constant *, 32> Shares1, Shares2;
    SmallVector<CallInst *, 32> DirectCalls;

    // Gather direct function calls that are candidates for transformation
    for (Instruction &I : instructions(f))
    {
        auto *CI = dyn_cast<CallInst>(&I);
        if (!CI)
            continue;

        // Get the called function (if it's a direct call)
        Function *Callee = CI->getCalledFunction();
        if (!Callee)
            continue;

        // Skip intrinsics and always-inline functions
        if (Callee->isIntrinsic())
            continue;

        if (Callee->hasFnAttribute(Attribute::AlwaysInline))
            continue;

        // Skip functions that start with special prefixes (internal helpers)
        StringRef CalleeName = Callee->getName();
        if (CalleeName.starts_with("__irshroud") ||
            CalleeName.starts_with("llvm.") ||
            CalleeName.starts_with("__cxa_") ||
            CalleeName.starts_with("__gxx_"))
            continue;

        // Apply probabilistic selection
        if (!Random::Chance(chance))
            continue;

        // Create the shares for this call
        // Share1: random aligned value
        // Share2: Share1 + actual callee address
        // At runtime: Address = Share2 - Share1 = actual address

        Constant *TargetAddr = ConstantExpr::getPtrToInt(Callee, IntPtrTy);
        uint64_t RandomVal = getRandomShareAligned();

        // For 64-bit targets, extend the random value
        if (IntPtrTy->getIntegerBitWidth() == 64)
        {
            RandomVal =
                (static_cast<uint64_t>(getRandomShareAligned()) << 32) |
                getRandomShareAligned();
        }

        Constant *Share1 =
            ConstantInt::get(IntPtrTy, APInt(IntPtrTy->getIntegerBitWidth(),
                                             RandomVal));
        Constant *Share2 = ConstantExpr::getAdd(TargetAddr, Share1);

        Shares1.push_back(Share1);
        Shares2.push_back(Share2);
        DirectCalls.push_back(CI);

        Logger::Info("[IndirectCall] Found call to {} in {}",
                     Callee->getName().str(), f.getName().str());
    }

    if (DirectCalls.empty())
    {
        Logger::Info("[IndirectCall] No direct calls to transform in {}",
                     f.getName().str());
        return false;
    }

    Logger::Info("[IndirectCall] Transforming {} direct calls in {}",
                 DirectCalls.size(), f.getName().str());

    // Create unique names for the global arrays
    std::string Prefix =
        ".icall." + f.getName().str() + "." + std::to_string(Random::UInt32());

    // Materialize all the shares into two constant global arrays
    ArrayType *ArrTy = ArrayType::get(IntPtrTy, Shares1.size());

    auto *GVAddrShares1 = new GlobalVariable(
        M, ArrTy, true, // isConstant
        GlobalValue::InternalLinkage, ConstantArray::get(ArrTy, Shares1),
        Prefix + ".shares1");

    auto *GVAddrShares2 = new GlobalVariable(
        M, ArrTy, true, // isConstant
        GlobalValue::InternalLinkage, ConstantArray::get(ArrTy, Shares2),
        Prefix + ".shares2");

    // Mark as used to prevent removal
    GVAddrShares1->setUnnamedAddr(GlobalValue::UnnamedAddr::None);
    GVAddrShares2->setUnnamedAddr(GlobalValue::UnnamedAddr::None);

    IRBuilder<> Builder(Ctx);
    auto *Zero = ConstantInt::get(Type::getInt64Ty(Ctx), 0);

    // Rewrite each call-site
    for (size_t Idx = 0; Idx < DirectCalls.size(); ++Idx)
    {
        CallInst *CI = DirectCalls[Idx];
        Builder.SetInsertPoint(CI);

        Constant *Index = ConstantInt::get(Type::getInt64Ty(Ctx), Idx);

        // Get pointers to the shares for this call
        Value *PtrS1 =
            Builder.CreateInBoundsGEP(ArrTy, GVAddrShares1, {Zero, Index});
        Value *PtrS2 =
            Builder.CreateInBoundsGEP(ArrTy, GVAddrShares2, {Zero, Index});

        // Load the shares (volatile to prevent optimization)
        Value *Share1 =
            Builder.CreateLoad(IntPtrTy, PtrS1, /* isVolatile */ true);
        Value *Share2 =
            Builder.CreateLoad(IntPtrTy, PtrS2, /* isVolatile */ true);

        // Compute the actual address: Address = Share2 - Share1
        Value *Address = Builder.CreateSub(Share2, Share1);

        // Convert to function pointer and set as the called operand
        Value *FuncPtr = Builder.CreateIntToPtr(Address, Builder.getPtrTy(0));

        // Update the call to use the computed address
        CI->setCalledOperand(FuncPtr);

        Logger::Info("[IndirectCall] Transformed call at index {}", Idx);
    }

    return true;
}
