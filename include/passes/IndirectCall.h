#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

/// IndirectCall obfuscation pass
///
/// This pass conceals the program's call graph by transforming direct function
/// calls into indirect calls. The target address is computed at runtime using
/// two random shares:
///
///   Address = Share2 - Share1
///
/// Where:
///   - Share1 is a randomly chosen aligned value
///   - Share2 = Share1 + ActualCalleeAddress
///
/// The shares are stored in global arrays, making static analysis unable to
/// determine which functions are being called without runtime analysis.
///
/// This obfuscation:
/// - Hides the call graph from static analyzers
/// - Makes IDA/Ghidra unable to show direct function references
/// - Adds runtime overhead due to the indirect call mechanism
class IndirectCall
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f,
                                       IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "IndirectCall",
        .CodeName = "ic",
    };

  private:
    static bool ObfuscateFunction(Function &f, int chance);
};
