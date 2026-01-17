#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

/// FunctionOutline pass - extracts basic blocks into new functions
/// 
/// This pass fragments functions by outlining selected basic blocks into new
/// dedicated functions. The outlined region is replaced with a call-site to
/// the newly-created function.
///
/// This disrupts static analysis tools that rely on examining the control-flow
/// graph of a function to understand its logic.
///
/// Annotation format: __attribute__((annotate("fo:iterations,probability")))
/// Example: __attribute__((annotate("fo:1,30"))) - 30% chance to outline each block
class FunctionOutline
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "FunctionOutline",
        .CodeName = "fo",
    };

  private:
    /// Check if a basic block is a candidate for outlining
    static bool IsOutlineCandidate(const BasicBlock &bb);

    /// Check if outlining may be unfavorable for a basic block
    static bool OutliningMayBeUnfavorable(const BasicBlock &bb);

    /// Perform the outlining on collected candidate blocks
    static bool OutlineBasicBlocks(Function &f, int probability);
};
