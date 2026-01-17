#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Function.h>

using namespace llvm;

// Pattern types for bogus control flow
enum class BCFPattern
{
    IfElse = 0,       // Simple if-else with altered block
    IfElseIf = 1,     // Multiple cascading branches with altered blocks
    WhileLoop = 2,    // Fake while loop (executes exactly once)
    DoWhile = 3,      // Fake do-while loop (executes exactly once)
    NestedWhile = 4,  // Nested fake loops for deeper obfuscation
    Random = 5,       // Randomly choose pattern per block
};

class BogusControlFlow
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);
    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "BogusControlFlow",
        .CodeName = "bcf",
    };

  private:
    // Pattern implementations
    static void ApplyIfElsePattern(BasicBlock *bb, Function &f, bool insertJunk);
    static void ApplyIfElseIfPattern(BasicBlock *bb, Function &f, int branchCount,
                                     bool insertJunk);
    static void ApplyWhilePattern(BasicBlock *bb, Function &f, bool insertJunk);
    static void ApplyDoWhilePattern(BasicBlock *bb, Function &f, bool insertJunk);
    static void ApplyNestedWhilePattern(BasicBlock *bb, Function &f, int depth,
                                        bool insertJunk);

    // Clone a basic block with remapped operands
    static BasicBlock *CloneBasicBlock(BasicBlock *bb, Function &f,
                                       const std::string &name);

    // Create opaque predicates (always true or always false but hard to analyze)
    static Value *CreateOpaquePredicate(IRBuilder<> &builder, Function &f,
                                        bool alwaysTrue);

    // Get or create a local variable for opaque predicates (per-function)
    static AllocaInst *GetOrCreateOpaqueLocal(Function &f);

    // Insert junk code into a block using JunkCodeInsertion utilities
    static void InsertJunkInBlock(BasicBlock *bb, int maxOps);
};
