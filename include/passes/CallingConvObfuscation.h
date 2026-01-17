#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/CallingConv.h>
#include <llvm/IR/Function.h>
#include <llvm/TargetParser/Triple.h>

using namespace llvm;

/// CallingConvObfuscation - Randomize calling conventions on internal functions
///
/// This pass randomly assigns different calling conventions to internal
/// functions, making it harder for reverse engineers to analyze the code.
/// Different builds will have different conventions assigned.
///
/// Key features:
/// - Only targets internal/private linkage functions (safe, no ABI issues)
/// - Automatically updates all call sites to use matching convention
/// - Selects from architecture-compatible conventions only
/// - Skips variadic functions (only C convention supports varargs)
///
/// Configuration options:
///   - PassIterations: Number of times to run (default: 1)
///   - CallingConvObfuscation.Chance: Percentage of functions to obfuscate (default: 100)
///
/// Code name: "ccobf"
///
/// Example usage:
///   __attribute__((annotate("ccobf")))
///   static int my_internal_func(int x) { ... }
///
class CallingConvObfuscation
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f,
                                        IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "CallingConvObfuscation",
        .CodeName = "ccobf",
    };

  private:
    /// Get a random compatible calling convention for the target architecture
    static CallingConv::ID GetRandomCallingConv(const Triple &TT,
                                                 bool isVarArg);

    /// Update all call sites to a function to use the new calling convention
    static void UpdateCallSites(Function &f, CallingConv::ID newCC);

    /// Check if a function is eligible for calling convention obfuscation
    static bool IsEligible(Function &f);

    /// Apply the obfuscation to a single function
    static bool ObfuscateFunction(Function &f);
};
