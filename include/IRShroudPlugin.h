#pragma once

#include <llvm/IR/PassManager.h>

using namespace llvm;

class IRShroudPlugin : public PassInfoMixin<IRShroudPlugin>
{
  public:
    PreservedAnalyses run(Module &m, ModuleAnalysisManager &);
};
