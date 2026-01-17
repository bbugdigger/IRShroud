#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>

using namespace llvm;

/// MergeFunctions pass - combines multiple functions into one dispatcher
///
/// This pass merges multiple functions into a single combined function that
/// uses a switch statement to dispatch to the appropriate logic based on
/// a function ID parameter. This obscures individual function logic and
/// makes reverse engineering more difficult.
///
/// The pass works at module level to find and merge compatible functions
/// (those with similar signatures or adaptable parameters).
///
/// Annotation format: __attribute__((annotate("mf:group_id")))
/// Functions with the same group_id will be merged together.
/// Example: __attribute__((annotate("mf:1"))) - merge into group 1
class MergeFunctions
{
  public:
    /// Structure to hold information about a function to be merged
    struct FunctionInfo
    {
        Function *Func;
        int GroupId;
        int FuncId; // Unique ID within the group
    };

    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    /// Module-level entry point for merging functions
    static bool RunOnModule(Module &m);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "MergeFunctions",
        .CodeName = "mf",
    };

  private:
    /// Check if a function can be merged
    static bool CanMerge(Function &f);

    /// Get the merge group ID from function metadata
    static int GetGroupId(Function &f);

    /// Create unified parameter type for a group of functions
    static FunctionType *CreateUnifiedType(LLVMContext &ctx,
                                           std::vector<FunctionInfo> &group);

    /// Create the merged dispatcher function
    static Function *CreateMergedFunction(Module &m,
                                          std::vector<FunctionInfo> &group,
                                          int group_id);

    /// Replace calls to original functions with calls to merged function
    static void RewriteCallSites(Module &m, Function *merged_fn,
                                 std::vector<FunctionInfo> &group);
};
