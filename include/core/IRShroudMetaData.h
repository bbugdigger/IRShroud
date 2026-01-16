#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>
#include <string>

using namespace llvm;

typedef std::vector<std::pair<std::string, uint64_t>> IRShroudMetaDataKV;

class IRShroudPassOptions
{
    MDNode *m_Node;

  public:
    explicit IRShroudPassOptions(MDNode *n) : m_Node(n) {}

    IRShroudFunctionPass GetPass();

    int Get(StringRef key);

    void RunPass(Function &f);
};

class IRShroudPassesMetadata
{
  public:
    static void AddPass(Function &f, StringRef kind, IRShroudMetaDataKV &key_vals);

    static void RemovePass(Function &f, const std::string &pass_name);

    static std::vector<IRShroudPassOptions> PassesOf(Function &f);

    static void Put(Instruction *i, StringRef kind_name, StringRef value);

    static StringRef Get(Instruction *i, StringRef kind_name);

    static void MarkObfuscated(Function &f);

    static bool IsObfuscated(Function &f);
};
