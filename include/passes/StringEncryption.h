#pragma once

#include <llvm/IR/Module.h>

using namespace llvm;

class StringEncryption
{
  public:
    // Run string encryption on the entire module
    // Should be called early in the pipeline so decryption code gets obfuscated
    static void RunOnModule(Module &m);

  private:
    struct EncryptedString
    {
        GlobalVariable *global;
        unsigned int struct_index; // -1 for simple strings
        int length;
        uint8_t key;
        bool is_struct;
    };

    static std::vector<EncryptedString> EncryptGlobalStrings(Module &m);
    static Function *CreateDecryptFunction(Module &m);
    static Function *CreateDecryptStubFunction(Module &m,
                                                std::vector<EncryptedString> &strings,
                                                Function *decrypt_func);
    static void InjectDecryptStubCall(Module &m, Function *decrypt_stub);
    static uint8_t GenerateKey();
    static void EncryptStringData(char *data, int length, uint8_t key);
};
