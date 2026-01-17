#include <passes/OpaqueConstants.h>
#include <core/IRShroudMetaData.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/NoFolder.h>

using namespace llvm;

// Static member definition
std::map<Function *, OpaqueConstantContext> OpaqueConstants::Contexts;

// ============================================================================
// Helper functions
// ============================================================================

/// Check if an instruction is eligible for constant obfuscation
static bool IsEligibleInstruction(const Instruction &I)
{
    // Only process certain instruction types that commonly use constants
    return isa<LoadInst>(I) || isa<StoreInst>(I) || isa<BinaryOperator>(I) ||
           isa<ReturnInst>(I) || isa<ICmpInst>(I) || isa<SelectInst>(I) ||
           isa<GetElementPtrInst>(I);
}

/// Check if a constant should be protected based on configuration
static bool ShouldProtectConstant(ConstantInt *CI, uint64_t min_value)
{
    if (!CI)
        return false;

    // Always allow zero and one (they have special handling)
    if (CI->isZero() || CI->isOne())
        return true;

    // Check against minimum value threshold
    uint64_t val = CI->getLimitedValue();
    return val >= min_value;
}

// ============================================================================
// OpaqueConstants implementation
// ============================================================================

void OpaqueConstants::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    int iterations_count = options->Get("PassIterations");
    if (iterations_count == 0)
        iterations_count = 1;

    int chance = options->Get("OpaqueConstants.Chance");
    if (chance == 0)
        chance = 100; // Default: transform all eligible constants

    uint64_t min_value = options->Get("OpaqueConstants.MinValue");
    // Default min_value is 0, meaning all constants are eligible

    for (int i = 0; i < iterations_count; i++)
    {
        if (!ObfuscateFunction(f, chance, min_value))
        {
            break;
        }
    }
}

void OpaqueConstants::RegisterFromAnnotation(Function &f,
                                             IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"OpaqueConstants.Chance", args->NextOrDefault(100)},
        {"OpaqueConstants.MinValue", args->NextOrDefault(0)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

OpaqueConstantContext *OpaqueConstants::GetOrCreateContext(Function &f)
{
    // Check if context already exists
    auto it = Contexts.find(&f);
    if (it != Contexts.end())
        return &it->second;

    // Create new context
    OpaqueConstantContext &ctx = Contexts[&f];

    const DataLayout &DL = f.getParent()->getDataLayout();
    Align PtrAlign(DL.getPointerSize());

    IRBuilder<NoFolder> IRB(f.getContext());
    BasicBlock &Entry = f.getEntryBlock();

    // Find insertion point after existing allocas
    for (Instruction &I : Entry)
    {
        if (!isa<AllocaInst>(&I))
        {
            IRB.SetInsertPoint(&I);
            break;
        }
    }

    // Create two stack variables for opaque computations
    ctx.T1 = IRB.CreateAlloca(IRB.getInt64Ty(), nullptr, "opaque.t1");
    ctx.T2 = IRB.CreateAlloca(IRB.getInt64Ty(), nullptr, "opaque.t2");

    // Initialize them with each other's addresses (cross-reference)
    // This provides entropy that can't be statically determined
    IRB.CreateAlignedStore(IRB.CreatePtrToInt(ctx.T2, IRB.getInt64Ty()), ctx.T1,
                           PtrAlign);
    IRB.CreateAlignedStore(IRB.CreatePtrToInt(ctx.T1, IRB.getInt64Ty()), ctx.T2,
                           PtrAlign);

    return &ctx;
}

Value *OpaqueConstants::GenerateOpaqueZero(Instruction &I,
                                           OpaqueConstantContext &ctx,
                                           Type *ty)
{
    IRBuilder<NoFolder> IRB(&I);

    // Load the opaque seeds
    Value *Seed1 = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T1, true);
    Value *Seed2 = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T2, true);

    // Truncate or extend to match the target type
    unsigned targetBits = ty->getIntegerBitWidth();
    if (targetBits < 64)
    {
        Seed1 = IRB.CreateTrunc(Seed1, ty);
        Seed2 = IRB.CreateTrunc(Seed2, ty);
    }
    else if (targetBits > 64)
    {
        Seed1 = IRB.CreateZExt(Seed1, ty);
        Seed2 = IRB.CreateZExt(Seed2, ty);
    }

    // Generate opaque zero using: (X ^ Y) - (Y ^ X) = 0
    // This works because XOR is commutative, so X^Y == Y^X
    Value *Masked = IRB.CreateXor(Seed1, Seed2);
    Value *X = IRB.CreateXor(Masked, Seed1);
    Value *Y = IRB.CreateXor(Masked, Seed2);

    Value *Xor1 = IRB.CreateXor(X, Y);
    Value *Xor2 = IRB.CreateXor(Y, X);
    Value *Zero = IRB.CreateSub(Xor1, Xor2);

    return Zero;
}

Value *OpaqueConstants::GenerateOpaqueOne(Instruction &I,
                                          OpaqueConstantContext &ctx, Type *ty)
{
    IRBuilder<NoFolder> IRB(&I);

    // Generate a random odd number
    uint64_t N = Random::IntRanged<uint64_t>(3, 101);
    if (N % 2 == 0)
        N++; // Ensure odd

    // Load an opaque seed
    Value *Seed = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T2, true);

    // Truncate or extend to match the target type
    unsigned targetBits = ty->getIntegerBitWidth();
    if (targetBits < 64)
    {
        Seed = IRB.CreateTrunc(Seed, ty);
    }
    else if (targetBits > 64)
    {
        Seed = IRB.CreateZExt(Seed, ty);
    }

    // Generate opaque one:
    // 1. XOR with odd number and back to get original seed (which we don't use
    // directly)
    // 2. OR with 1 to ensure LSB is set
    // 3. AND with 1 to extract just the LSB
    // Result: always 1

    Value *NConst = ConstantInt::get(ty, N);
    Value *Masked = IRB.CreateXor(NConst, Seed);
    Value *Even = IRB.CreateXor(Masked, Seed);

    Value *One = ConstantInt::get(ty, 1);
    Value *Or = IRB.CreateOr(Even, One);
    Value *OpaqueOne = IRB.CreateAnd(Or, One);

    return OpaqueOne;
}

Value *OpaqueConstants::GenerateOpaqueConstant(Instruction &I,
                                               OpaqueConstantContext &ctx,
                                               ConstantInt *ci)
{
    uint64_t val = ci->getLimitedValue();

    // Can't handle 0 or 1 with this method (they have special handlers)
    if (val <= 1)
        return nullptr;

    // Can't handle max value (would cause issues with split)
    if (val == std::numeric_limits<uint64_t>::max())
        return nullptr;

    Type *ty = ci->getType();
    IRBuilder<NoFolder> IRB(&I);

    // Split the constant into two random parts: LHS + RHS = val
    uint64_t RHS = Random::IntRanged<uint64_t>(1, val - 1);
    uint64_t LHS = val - RHS;

    // Load opaque seeds
    Value *V1 = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T1, true);
    Value *V2 = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T2, true);

    // Truncate or extend to match the target type
    unsigned targetBits = ty->getIntegerBitWidth();
    if (targetBits < 64)
    {
        V1 = IRB.CreateTrunc(V1, ty);
        V2 = IRB.CreateTrunc(V2, ty);
    }
    else if (targetBits > 64)
    {
        V1 = IRB.CreateZExt(V1, ty);
        V2 = IRB.CreateZExt(V2, ty);
    }

    // Generate opaque zero: (V1 ^ V2) - (V2 ^ V1) = 0
    Value *Xor1 = IRB.CreateXor(V1, V2);
    Value *Xor2 = IRB.CreateXor(V2, V1);
    Value *OpaqueZero = IRB.CreateSub(Xor1, Xor2);

    // Add the split values to opaque zero
    Value *OpaqueLHS =
        IRB.CreateAdd(OpaqueZero, ConstantInt::get(ty, LHS, false));
    Value *OpaqueRHS =
        IRB.CreateAdd(OpaqueZero, ConstantInt::get(ty, RHS, false));

    // Store them back to context variables (adds more complexity)
    const DataLayout &DL = I.getModule()->getDataLayout();
    Align PtrAlign(DL.getPointerSize());

    // Extend back to 64-bit for storage if needed
    if (targetBits < 64)
    {
        OpaqueLHS = IRB.CreateZExt(OpaqueLHS, IRB.getInt64Ty());
        OpaqueRHS = IRB.CreateZExt(OpaqueRHS, IRB.getInt64Ty());
    }
    else if (targetBits > 64)
    {
        OpaqueLHS = IRB.CreateTrunc(OpaqueLHS, IRB.getInt64Ty());
        OpaqueRHS = IRB.CreateTrunc(OpaqueRHS, IRB.getInt64Ty());
    }

    IRB.CreateStore(OpaqueLHS, ctx.T2, true);
    IRB.CreateStore(OpaqueRHS, ctx.T1, true);

    // Load them back and add together
    Value *LoadLHS = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T2, true);
    Value *LoadRHS = IRB.CreateLoad(IRB.getInt64Ty(), ctx.T1, true);

    // Truncate/extend back to target type
    if (targetBits < 64)
    {
        LoadLHS = IRB.CreateTrunc(LoadLHS, ty);
        LoadRHS = IRB.CreateTrunc(LoadRHS, ty);
    }
    else if (targetBits > 64)
    {
        LoadLHS = IRB.CreateZExt(LoadLHS, ty);
        LoadRHS = IRB.CreateZExt(LoadRHS, ty);
    }

    Value *Result = IRB.CreateAdd(LoadLHS, LoadRHS);

    return Result;
}

bool OpaqueConstants::ProcessInstruction(Instruction &I,
                                         OpaqueConstantContext &ctx, int chance,
                                         uint64_t min_value)
{
    if (!IsEligibleInstruction(I))
        return false;

    bool changed = false;

    // Process each operand
    for (Use &Op : I.operands())
    {
        auto *CI = dyn_cast<ConstantInt>(Op);
        if (!CI)
            continue;

        // Apply probability check
        if (!Random::Chance(chance))
            continue;

        // Check if this constant should be protected
        if (!ShouldProtectConstant(CI, min_value))
            continue;

        Value *NewVal = nullptr;

        if (CI->isZero())
        {
            NewVal = GenerateOpaqueZero(I, ctx, CI->getType());
        }
        else if (CI->isOne())
        {
            NewVal = GenerateOpaqueOne(I, ctx, CI->getType());
        }
        else
        {
            NewVal = GenerateOpaqueConstant(I, ctx, CI);
        }

        if (NewVal)
        {
            Op.set(NewVal);
            changed = true;
        }
    }

    return changed;
}

bool OpaqueConstants::ObfuscateFunction(Function &f, int chance,
                                        uint64_t min_value)
{
    Logger::Info("[OpaqueConstants] Processing function: {}",
                 f.getName().str());

    OpaqueConstantContext *ctx = GetOrCreateContext(f);
    if (!ctx)
    {
        Logger::Warn("[OpaqueConstants] Failed to create context for {}",
                     f.getName().str());
        return false;
    }

    bool changed = false;
    int constants_obfuscated = 0;

    // Collect instructions first to avoid iterator invalidation
    SmallVector<Instruction *, 64> instructions;
    for (BasicBlock &BB : f)
    {
        // Skip blocks that loop back to themselves (potential infinite loops)
        bool selfLoop = false;
        for (BasicBlock *Succ : successors(&BB))
        {
            if (Succ == &BB)
            {
                selfLoop = true;
                break;
            }
        }
        if (selfLoop)
            continue;

        for (Instruction &I : BB)
        {
            instructions.push_back(&I);
        }
    }

    // Process each instruction
    for (Instruction *I : instructions)
    {
        if (ProcessInstruction(*I, *ctx, chance, min_value))
        {
            changed = true;
            constants_obfuscated++;
        }
    }

    if (constants_obfuscated > 0)
    {
        Logger::Info("[OpaqueConstants] Obfuscated {} constants in {}",
                     constants_obfuscated, f.getName().str());
    }

    return changed;
}
