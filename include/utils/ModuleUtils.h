#pragma once

#include <llvm/IR/Module.h>

using namespace llvm;

class ModuleUtils
{

  public:
    static void ShuffleGlobals(Module &m);

    static void ShuffleFunctions(Module &m);

    static void ExpandCustomAnnotations(Module &m);

    static void AddMetaData(const char *meta_data);

    static void Finalize(Module &m);
};
