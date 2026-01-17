#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Function.h>

using namespace llvm;

class JunkCodeInsertion
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "JunkCodeInsertion",
        .CodeName = "jci",
    };

    // Junk code generators - public for reuse by other passes (e.g., BogusControlFlow)
    static void GenerateDeadArithmetic(IRBuilder<> &builder, int max_ops);
    static void GenerateOpaquePredicate(IRBuilder<> &builder, BasicBlock &bb);
    static void GenerateFakeFunctionCall(IRBuilder<> &builder, Module *m);
    static void GenerateDeadStore(IRBuilder<> &builder);
    static void GenerateFakeLoop(IRBuilder<> &builder, Function &f);

  private:
    // Helper to get or create a junk function
    static Function *GetOrCreateJunkFunction(Module *m, int index);
};
