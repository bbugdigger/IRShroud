#include <passes/CallingConvObfuscation.h>
#include <core/IRShroudMetaData.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/CallingConv.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

using namespace llvm;

// ============================================================================
// Calling Convention Tables by Architecture
// ============================================================================

// x86_64 compatible calling conventions
static const CallingConv::ID X86_64_Conventions[] = {
    CallingConv::C,
    CallingConv::Fast,
    CallingConv::Cold,
    CallingConv::PreserveMost,
    CallingConv::PreserveAll,
    CallingConv::X86_64_SysV,
    CallingConv::X86_RegCall,
    // Note: We avoid PreserveNone as it's very aggressive and may cause issues
    // Note: We avoid Win64 on non-Windows to prevent ABI mismatches
};
static const size_t X86_64_ConventionsCount =
    sizeof(X86_64_Conventions) / sizeof(X86_64_Conventions[0]);

// x86 (32-bit) compatible calling conventions
static const CallingConv::ID X86_32_Conventions[] = {
    CallingConv::C,
    CallingConv::Fast,
    CallingConv::Cold,
    CallingConv::X86_StdCall,
    CallingConv::X86_FastCall,
    CallingConv::X86_ThisCall,
};
static const size_t X86_32_ConventionsCount =
    sizeof(X86_32_Conventions) / sizeof(X86_32_Conventions[0]);

// AArch64 compatible calling conventions
static const CallingConv::ID AArch64_Conventions[] = {
    CallingConv::C,
    CallingConv::Fast,
    CallingConv::Cold,
    CallingConv::PreserveMost,
    CallingConv::PreserveAll,
    // Swift conventions could be added but may require runtime support
};
static const size_t AArch64_ConventionsCount =
    sizeof(AArch64_Conventions) / sizeof(AArch64_Conventions[0]);

// ARM (32-bit) compatible calling conventions
static const CallingConv::ID ARM_Conventions[] = {
    CallingConv::C,
    CallingConv::Fast,
    CallingConv::Cold,
    CallingConv::ARM_AAPCS,
    CallingConv::ARM_AAPCS_VFP,
};
static const size_t ARM_ConventionsCount =
    sizeof(ARM_Conventions) / sizeof(ARM_Conventions[0]);

// Generic fallback (just C and Fast)
static const CallingConv::ID Generic_Conventions[] = {
    CallingConv::C,
    CallingConv::Fast,
    CallingConv::Cold,
};
static const size_t Generic_ConventionsCount =
    sizeof(Generic_Conventions) / sizeof(Generic_Conventions[0]);

// ============================================================================
// Helper Functions
// ============================================================================

/// Get a human-readable name for a calling convention
static const char *GetCallingConvName(CallingConv::ID CC)
{
    switch (CC)
    {
    case CallingConv::C:
        return "C";
    case CallingConv::Fast:
        return "Fast";
    case CallingConv::Cold:
        return "Cold";
    case CallingConv::PreserveMost:
        return "PreserveMost";
    case CallingConv::PreserveAll:
        return "PreserveAll";
    case CallingConv::X86_StdCall:
        return "X86_StdCall";
    case CallingConv::X86_FastCall:
        return "X86_FastCall";
    case CallingConv::X86_ThisCall:
        return "X86_ThisCall";
    case CallingConv::X86_64_SysV:
        return "X86_64_SysV";
    case CallingConv::X86_RegCall:
        return "X86_RegCall";
    case CallingConv::Win64:
        return "Win64";
    case CallingConv::ARM_AAPCS:
        return "ARM_AAPCS";
    case CallingConv::ARM_AAPCS_VFP:
        return "ARM_AAPCS_VFP";
    case CallingConv::Swift:
        return "Swift";
    case CallingConv::SwiftTail:
        return "SwiftTail";
    case CallingConv::Tail:
        return "Tail";
    case CallingConv::GHC:
        return "GHC";
    default:
        return "Unknown";
    }
}

// ============================================================================
// CallingConvObfuscation Implementation
// ============================================================================

void CallingConvObfuscation::RunOnFunction(Function &f,
                                            IRShroudPassOptions *options)
{
    int iterations = options->Get("PassIterations");
    if (iterations == 0)
        iterations = 1;

    int chance = options->Get("CallingConvObfuscation.Chance");
    if (chance == 0)
        chance = 100; // Default: obfuscate all eligible functions

    // Check eligibility
    if (!IsEligible(f))
    {
        Logger::Info("[CallingConvObfuscation] Skipping {} - not eligible",
                     demangle(f.getName()));
        return;
    }

    // Apply probability
    if (!Random::Chance(chance))
    {
        Logger::Info("[CallingConvObfuscation] Skipping {} - probability check",
                     demangle(f.getName()));
        return;
    }

    // Apply obfuscation (only need one iteration for CC changes)
    ObfuscateFunction(f);
}

void CallingConvObfuscation::RegisterFromAnnotation(
    Function &f, IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"CallingConvObfuscation.Chance", args->NextOrDefault(100)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

bool CallingConvObfuscation::IsEligible(Function &f)
{
    // Must have a body (not just a declaration)
    if (f.isDeclaration())
    {
        return false;
    }

    // Must be internal or private linkage (not externally visible)
    // This ensures we control all callers
    if (!f.hasInternalLinkage() && !f.hasPrivateLinkage())
    {
        return false;
    }

    // Cannot obfuscate variadic functions - only C convention supports varargs
    if (f.isVarArg())
    {
        return false;
    }

    // Skip functions with certain attributes that may conflict
    if (f.hasFnAttribute(Attribute::Naked))
    {
        return false;
    }

    // Skip intrinsics
    if (f.isIntrinsic())
    {
        return false;
    }

    // Skip functions with reserved prefixes
    StringRef name = f.getName();
    if (name.starts_with("llvm.") || name.starts_with("__cxa_") ||
        name.starts_with("__gxx_") || name.starts_with("__irshroud") ||
        name.starts_with("__strenc") || name.starts_with("__junk_"))
    {
        return false;
    }

    // Skip functions whose address is taken (may be called via pointer)
    // Actually, we CAN obfuscate these if we're careful, but for safety skip
    if (f.hasAddressTaken())
    {
        return false;
    }

    // Skip functions with inline assembly (may have register assumptions)
    for (const BasicBlock &bb : f)
    {
        for (const Instruction &i : bb)
        {
            if (const auto *ci = dyn_cast<CallInst>(&i))
            {
                if (ci->isInlineAsm())
                {
                    return false;
                }
            }
        }
    }

    return true;
}

CallingConv::ID CallingConvObfuscation::GetRandomCallingConv(const Triple &TT,
                                                              bool isVarArg)
{
    // Variadic functions must use C calling convention
    if (isVarArg)
    {
        return CallingConv::C;
    }

    const CallingConv::ID *conventions;
    size_t count;

    // Select convention table based on architecture
    if (TT.isX86())
    {
        if (TT.isArch64Bit())
        {
            conventions = X86_64_Conventions;
            count = X86_64_ConventionsCount;
        }
        else
        {
            conventions = X86_32_Conventions;
            count = X86_32_ConventionsCount;
        }
    }
    else if (TT.isAArch64())
    {
        conventions = AArch64_Conventions;
        count = AArch64_ConventionsCount;
    }
    else if (TT.isARM() || TT.isThumb())
    {
        conventions = ARM_Conventions;
        count = ARM_ConventionsCount;
    }
    else
    {
        // Fallback for other architectures
        conventions = Generic_Conventions;
        count = Generic_ConventionsCount;
    }

    // Select random convention
    size_t index = Random::IntRanged<size_t>(0, count - 1);
    return conventions[index];
}

void CallingConvObfuscation::UpdateCallSites(Function &f,
                                              CallingConv::ID newCC)
{
    // Update all users of this function
    for (User *u : f.users())
    {
        if (auto *ci = dyn_cast<CallInst>(u))
        {
            // Direct call instruction
            if (ci->getCalledFunction() == &f)
            {
                ci->setCallingConv(newCC);
            }
        }
        else if (auto *ii = dyn_cast<InvokeInst>(u))
        {
            // Invoke instruction (for exception handling)
            if (ii->getCalledFunction() == &f)
            {
                ii->setCallingConv(newCC);
            }
        }
        else if (auto *cb = dyn_cast<CallBrInst>(u))
        {
            // CallBr instruction (rare, but handle it)
            if (cb->getCalledFunction() == &f)
            {
                cb->setCallingConv(newCC);
            }
        }
        // Note: We skip ConstantExpr users (bitcasts, etc.) because we already
        // filtered out functions with address taken. If a function's address
        // is used in a constant expression, hasAddressTaken() would return true.
    }
}

bool CallingConvObfuscation::ObfuscateFunction(Function &f)
{
    Module *m = f.getParent();
    const Triple TT(m->getTargetTriple());

    // Get current calling convention
    CallingConv::ID currentCC = f.getCallingConv();

    // Get a random new calling convention
    CallingConv::ID newCC = GetRandomCallingConv(TT, f.isVarArg());

    // If we got the same convention, try a few more times to get a different one
    int attempts = 0;
    while (newCC == currentCC && attempts < 5)
    {
        newCC = GetRandomCallingConv(TT, f.isVarArg());
        attempts++;
    }

    // If still the same (small convention pool), that's okay
    if (newCC == currentCC)
    {
        Logger::Info(
            "[CallingConvObfuscation] {} - kept {} (no different option)",
            demangle(f.getName()), GetCallingConvName(currentCC));
        return false;
    }

    // Apply the new calling convention to the function
    f.setCallingConv(newCC);

    // Update all call sites
    UpdateCallSites(f, newCC);

    Logger::Info("[CallingConvObfuscation] {} - changed {} -> {}",
                 demangle(f.getName()), GetCallingConvName(currentCC),
                 GetCallingConvName(newCC));

    return true;
}
