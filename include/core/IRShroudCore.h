#pragma once

#include <llvm/IR/Function.h>

using namespace llvm;

class IRShroud
{
  public:
    static void RunOnFunction(Function &f);
};
