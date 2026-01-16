#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

class BasicBlockSplitter
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "BasicBlockSplitter",
        .CodeName = "bbs",
    };

  private:
    static void ObfuscateFunction(Function &f, int min_block_size,
                                  int max_block_size, int block_split_chance);
};
