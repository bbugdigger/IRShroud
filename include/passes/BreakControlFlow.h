#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

/// BreakControlFlow obfuscation pass
///
/// This pass creates a trampoline function that obscures the actual function
/// being called. It works by:
/// 1. Cloning the original function
/// 2. Replacing the original function body with a trampoline
/// 3. Injecting assembly "breaking stub" as prologue data to the cloned function
/// 4. The trampoline calculates the address of the cloned function + prologue
/// size
///    and jumps there indirectly
///
/// This confuses static analysis tools because the actual function call is
/// indirect and the prologue contains junk bytes that look like invalid
/// instructions.
///
/// Supported architectures: x86_64, AArch64, ARM/Thumb
class BreakControlFlow
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f,
                                       IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "BreakControlFlow",
        .CodeName = "bcfg",
    };

  private:
    static bool ObfuscateFunction(Function &f);
};
