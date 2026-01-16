#pragma once

#include <llvm/IR/Function.h>
#include <vector>

using namespace llvm;

class IRShroudPassOptions;

class IRShroudAnnotationArgs
{
    std::vector<int> m_Args;
    int m_Index;

  public:
    explicit IRShroudAnnotationArgs(std::vector<int> args);
    int Next();
    int NextOrDefault(int default_value);
};

typedef struct
{
    std::function<void(Function &f, IRShroudPassOptions *options)> RunOnFunction;
    std::function<void(Function &f, IRShroudAnnotationArgs *args)>
        RegisterFromAnnotation;
    const char *Name;
    const char *CodeName;
} IRShroudFunctionPass;

extern std::vector<IRShroudFunctionPass> irshroud_passes;
