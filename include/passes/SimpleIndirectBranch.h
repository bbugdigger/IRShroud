#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

class SimpleIndirectBranch
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "SimpleIndirectBranch",
        .CodeName = "sibr",
    };

  private:
    static void ObfuscateFunction(Function &f, int replace_br_chance);
};
