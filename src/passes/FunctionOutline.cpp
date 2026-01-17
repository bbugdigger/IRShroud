#include <passes/FunctionOutline.h>
#include <core/IRShroudMetaData.h>
#include <utils/FunctionUtils.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/Transforms/Utils/CodeExtractor.h>

using namespace llvm;

// ============================================================================
// Helper functions
// ============================================================================

/// Check if an intrinsic depends on stack frame state
static bool IsStackFrameDependentIntrinsic(Intrinsic::ID id)
{
    switch (id)
    {
    case Intrinsic::vastart:
    case Intrinsic::vacopy:
    case Intrinsic::vaend:
    case Intrinsic::localaddress:
    case Intrinsic::localescape:
    case Intrinsic::localrecover:
    case Intrinsic::stacksave:
    case Intrinsic::stackrestore:
    case Intrinsic::stackprotector:
        return true;
    default:
        return false;
    }
}

/// Check if a basic block contains swift error alloca
static bool ContainsSwiftErrorAlloca(const BasicBlock &bb)
{
    for (const Instruction &i : bb)
    {
        if (const auto *ai = dyn_cast<AllocaInst>(&i))
        {
            if (ai->isSwiftError())
                return true;
        }
    }
    return false;
}

/// Check if basic block is an exception handling block
static bool IsEHBlock(const BasicBlock &bb)
{
    return bb.isEHPad() || bb.isLandingPad();
}

/// Check if inputs have swift error/self attributes
static bool HasSwiftErrorOrSwiftSelfAttribute(const SetVector<Value *> &inputs)
{
    for (Value *v : inputs)
    {
        if (auto *ai = dyn_cast<AllocaInst>(v))
        {
            if (ai->isSwiftError())
                return true;
        }
        if (auto *arg = dyn_cast<Argument>(v))
        {
            if (arg->hasSwiftErrorAttr())
                return true;
        }

        for (const auto *u : v->users())
        {
            if (auto *cb = dyn_cast<CallBase>(u))
            {
                for (unsigned i = 0; i < cb->arg_size(); ++i)
                {
                    if (cb->getArgOperand(i) == v &&
                        (cb->paramHasAttr(i, Attribute::SwiftError) ||
                         cb->paramHasAttr(i, Attribute::SwiftSelf)))
                        return true;
                }
            }
        }
    }
    return false;
}

/// Erase lifetime markers from a function
static void EraseLifetimeMarkers(Function *f)
{
    SmallVector<Instruction *, 16> to_remove;

    for (BasicBlock &bb : *f)
    {
        for (Instruction &i : bb)
        {
            if (auto *ii = dyn_cast<IntrinsicInst>(&i))
            {
                Intrinsic::ID id = ii->getIntrinsicID();
                if (id == Intrinsic::lifetime_start ||
                    id == Intrinsic::lifetime_end)
                {
                    to_remove.push_back(ii);
                }
            }
        }
    }

    for (Instruction *i : to_remove)
    {
        i->eraseFromParent();
    }
}

// ============================================================================
// FunctionOutline implementation
// ============================================================================

bool FunctionOutline::OutliningMayBeUnfavorable(const BasicBlock &bb)
{
    for (const Instruction &i : bb)
    {
        // Skip intrinsics that depend on stack frame
        if (auto *ii = dyn_cast<IntrinsicInst>(&i))
        {
            if (IsStackFrameDependentIntrinsic(ii->getIntrinsicID()))
                return true;
        }

        // Skip certain call types
        if (auto *cb = dyn_cast<CallBase>(&i))
        {
            if (cb->isMustTailCall())
                return true;
            if (cb->isInlineAsm())
                return true;
            if (isa<CallBrInst>(cb))
                return true;
        }
    }
    return false;
}

bool FunctionOutline::IsOutlineCandidate(const BasicBlock &bb)
{
    // Block too small - not worth outlining
    if (bb.size() < 3)
        return false;

    // Skip blocks with address taken, exception handling, or swift error
    if (bb.hasAddressTaken() || IsEHBlock(bb) || ContainsSwiftErrorAlloca(bb) ||
        OutliningMayBeUnfavorable(bb))
        return false;

    // Check terminator
    const Instruction *term = bb.getTerminator();
    if (isa<InvokeInst>(term) || isa<ResumeInst>(term) || isa<CallBrInst>(term))
        return false;

    return true;
}

bool FunctionOutline::OutlineBasicBlocks(Function &f, int probability)
{
    SmallVector<BasicBlock *, 32> to_outline;
    to_outline.reserve(f.size());

    // Collect basic blocks to outline
    for (BasicBlock &bb : f)
    {
        // Never outline entry block
        if (&bb == &f.getEntryBlock())
            continue;

        // Check if eligible for outlining
        if (!IsOutlineCandidate(bb))
            continue;

        // Apply probability
        if (Random::Chance(probability))
        {
            to_outline.push_back(&bb);
        }
    }

    if (to_outline.empty())
    {
        return false;
    }

    CodeExtractorAnalysisCache ceac(f);
    unsigned outlined_count = 0;

    for (BasicBlock *bb : to_outline)
    {
        SmallVector<BasicBlock *, 1> region{bb};
        CodeExtractor ce(region);

        // Skip if CodeExtractor says it's not eligible
        if (!ce.isEligible())
            continue;

        // Check inputs for swift attributes
        SetVector<Value *> inputs, outputs, sink_cands;
        ce.findInputsOutputs(inputs, outputs, sink_cands);

        if (HasSwiftErrorOrSwiftSelfAttribute(inputs))
            continue;

        // Perform the extraction
        if (Function *outlined_fn = ce.extractCodeRegion(ceac))
        {
            // Mark the outlined function to not be processed again
            IRShroudPassesMetadata::MarkObfuscated(*outlined_fn);

            // Give it a meaningful name
            std::string new_name = "__irshroud_outlined_" + f.getName().str() +
                                   "_" + std::to_string(outlined_count);
            outlined_fn->setName(new_name);

            // Set internal linkage to allow optimizations
            outlined_fn->setLinkage(GlobalValue::InternalLinkage);

            // Remove lifetime markers that may cause issues
            EraseLifetimeMarkers(outlined_fn);

            Logger::Info("[FunctionOutline] Created outlined function: {}",
                         outlined_fn->getName().str());
            ++outlined_count;
        }
    }

    if (outlined_count == 0)
        return false;

    Logger::Info("[FunctionOutline] Outlined {} basic blocks from {}",
                 outlined_count, demangle(f.getName()));

    // Erase any remaining lifetime markers in original function
    EraseLifetimeMarkers(&f);

    return true;
}

void FunctionOutline::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    // Skip functions with C++ exceptions
    if (FunctionUtils::HasCXXExceptions(f))
    {
        Logger::Info("[FunctionOutline] Skipping {} - has C++ exceptions",
                     demangle(f.getName()));
        return;
    }

    // Skip very small functions
    if (f.size() < 3)
    {
        Logger::Info("[FunctionOutline] Skipping {} - too few basic blocks",
                     demangle(f.getName()));
        return;
    }

    int iterations = options->Get("PassIterations");
    if (iterations == 0)
        iterations = 1;

    int probability = options->Get("FunctionOutline.Probability");
    if (probability == 0)
        probability = 30; // Default 30% probability

    Logger::Info("[FunctionOutline] Processing {} (iterations={}, prob={}%)",
                 demangle(f.getName()), iterations, probability);

    for (int i = 0; i < iterations; i++)
    {
        if (!OutlineBasicBlocks(f, probability))
        {
            // No more blocks to outline
            break;
        }
    }
}

void FunctionOutline::RegisterFromAnnotation(Function &f,
                                             IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"FunctionOutline.Probability", args->NextOrDefault(30)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}
