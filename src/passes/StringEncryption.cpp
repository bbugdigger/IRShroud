#include <passes/StringEncryption.h>
#include <utils/Logger.h>
#include <utils/Random.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Transforms/Utils/ModuleUtils.h>
#include <cstring>
#include <vector>

void StringEncryption::RunOnModule(Module &m)
{
    // Encrypt all global strings
    std::vector<EncryptedString> encrypted_strings = EncryptGlobalStrings(m);

    if (encrypted_strings.empty())
    {
        Logger::Info("StringEncryption: No strings to encrypt");
        return;
    }

    Logger::Info("StringEncryption: Encrypted {} strings", encrypted_strings.size());

    // Create the decryption function
    Function *decrypt_func = CreateDecryptFunction(m);

    // Create stub function that decrypts all strings
    Function *decrypt_stub = CreateDecryptStubFunction(m, encrypted_strings, decrypt_func);

    // Inject call to decrypt stub at program entry
    InjectDecryptStubCall(m, decrypt_stub);
}

uint8_t StringEncryption::GenerateKey()
{
    // Generate a non-zero key for XOR encryption
    uint8_t key;
    do
    {
        key = static_cast<uint8_t>(Random::UInt32() & 0xFF);
    } while (key == 0);
    return key;
}

void StringEncryption::EncryptStringData(char *data, int length, uint8_t key)
{
    for (int i = 0; i < length; i++)
    {
        data[i] ^= key;
    }
}

std::vector<StringEncryption::EncryptedString>
StringEncryption::EncryptGlobalStrings(Module &m)
{
    std::vector<EncryptedString> encrypted_strings;
    LLVMContext &ctx = m.getContext();

    for (GlobalVariable &glob : m.globals())
    {
        // Skip external and uninitialized globals
        if (!glob.hasInitializer() || glob.hasExternalLinkage())
            continue;

        // Skip LLVM internal globals (annotations, metadata, etc.)
        if (StringRef name = glob.getName(); name.starts_with("llvm."))
            continue;

        // Skip debug and llvm sections
        if (glob.hasSection() &&
            (StringRef(glob.getSection()).starts_with("debug") ||
             StringRef(glob.getSection()).starts_with("llvm")))
            continue;

        // Skip if already processed (has our marker)
        if (glob.hasSection() && glob.getSection() == ".strenc")
            continue;

        Constant *initializer = glob.getInitializer();

        // Handle simple string constants
        if (auto *cda = dyn_cast<ConstantDataArray>(initializer))
        {
            if (!cda->isString())
                continue;

            StringRef str_val = cda->getAsString();
            const char *data = str_val.data();
            int size = str_val.size();

            // Skip empty strings
            if (size <= 1)
                continue;

            // Generate encryption key
            uint8_t key = GenerateKey();

            // Create encrypted copy
            char *encrypted_data = new char[size];
            std::memcpy(encrypted_data, data, size);
            EncryptStringData(encrypted_data, size, key);

            // Create new constant with encrypted data
            Constant *new_const =
                ConstantDataArray::getString(ctx, StringRef(encrypted_data, size), false);

            // Replace initializer
            glob.setInitializer(new_const);
            glob.setConstant(false); // Must be writable for decryption

            // Mark as encrypted
            glob.setSection(".strenc");

            encrypted_strings.push_back({&glob, 0, size, key, false});

            delete[] encrypted_data;
        }
        // Handle struct containing strings (e.g., C++ string literals)
        else if (auto *cs = dyn_cast<ConstantStruct>(initializer))
        {
            for (unsigned int i = 0; i < initializer->getNumOperands(); i++)
            {
                auto *cda = dyn_cast<ConstantDataArray>(cs->getOperand(i));
                if (!cda || !cda->isString())
                    continue;

                StringRef str_val = cda->getAsString();
                const char *data = str_val.data();
                int size = str_val.size();

                // Skip empty strings
                if (size <= 1)
                    continue;

                // Generate encryption key
                uint8_t key = GenerateKey();

                // Create encrypted copy
                char *encrypted_data = new char[size];
                std::memcpy(encrypted_data, data, size);
                EncryptStringData(encrypted_data, size, key);

                // Create new constant
                Constant *new_const =
                    ConstantDataArray::getString(ctx, StringRef(encrypted_data, size), false);

                // Replace struct operand
                cs->setOperand(i, new_const);
                glob.setConstant(false);

                // Mark as encrypted
                glob.setSection(".strenc");

                encrypted_strings.push_back({&glob, i, size, key, true});

                delete[] encrypted_data;
            }
        }
    }

    return encrypted_strings;
}

// Creates a function:
// void __strenc_decrypt(char *str, int len, char key) {
//     for (int i = 0; i < len; i++) {
//         str[i] ^= key;
//     }
// }
Function *StringEncryption::CreateDecryptFunction(Module &m)
{
    LLVMContext &ctx = m.getContext();

    // Function signature: void(i8*, i32, i8)
    Type *void_ty = Type::getVoidTy(ctx);
    Type *i8_ptr_ty = PointerType::getUnqual(Type::getInt8Ty(ctx));
    Type *i32_ty = Type::getInt32Ty(ctx);
    Type *i8_ty = Type::getInt8Ty(ctx);

    FunctionType *func_ty = FunctionType::get(void_ty, {i8_ptr_ty, i32_ty, i8_ty}, false);

    Function *decrypt_func =
        Function::Create(func_ty, Function::InternalLinkage, "__strenc_decrypt", m);
    decrypt_func->setCallingConv(CallingConv::C);

    // Get function arguments
    Function::arg_iterator args = decrypt_func->arg_begin();
    Value *str_ptr = args++;
    str_ptr->setName("str");
    Value *len = args++;
    len->setName("len");
    Value *key = args++;
    key->setName("key");

    // Create basic blocks
    BasicBlock *entry_bb = BasicBlock::Create(ctx, "entry", decrypt_func);
    BasicBlock *loop_header = BasicBlock::Create(ctx, "loop_header", decrypt_func);
    BasicBlock *loop_body = BasicBlock::Create(ctx, "loop_body", decrypt_func);
    BasicBlock *exit_bb = BasicBlock::Create(ctx, "exit", decrypt_func);

    // Entry block: check if len > 0
    IRBuilder<> entry_builder(entry_bb);
    Value *len_positive =
        entry_builder.CreateICmpSGT(len, ConstantInt::get(i32_ty, 0), "len_positive");
    entry_builder.CreateCondBr(len_positive, loop_header, exit_bb);

    // Loop header: phi for index
    IRBuilder<> header_builder(loop_header);
    PHINode *idx = header_builder.CreatePHI(i32_ty, 2, "idx");
    idx->addIncoming(ConstantInt::get(i32_ty, 0), entry_bb);

    // Check loop condition
    Value *loop_cond = header_builder.CreateICmpSLT(idx, len, "loop_cond");
    header_builder.CreateCondBr(loop_cond, loop_body, exit_bb);

    // Loop body: decrypt one byte
    IRBuilder<> body_builder(loop_body);

    // Get pointer to current byte
    Value *byte_ptr = body_builder.CreateGEP(i8_ty, str_ptr, idx, "byte_ptr");

    // Load byte
    Value *byte_val = body_builder.CreateLoad(i8_ty, byte_ptr, "byte_val");

    // XOR with key
    Value *decrypted = body_builder.CreateXor(byte_val, key, "decrypted");

    // Store back
    body_builder.CreateStore(decrypted, byte_ptr);

    // Increment index
    Value *next_idx = body_builder.CreateAdd(idx, ConstantInt::get(i32_ty, 1), "next_idx");
    idx->addIncoming(next_idx, loop_body);

    body_builder.CreateBr(loop_header);

    // Exit block
    IRBuilder<> exit_builder(exit_bb);
    exit_builder.CreateRetVoid();

    return decrypt_func;
}

// Creates a stub function that decrypts all encrypted strings
Function *StringEncryption::CreateDecryptStubFunction(
    Module &m, std::vector<EncryptedString> &strings, Function *decrypt_func)
{
    LLVMContext &ctx = m.getContext();

    // Function signature: void()
    FunctionType *func_ty = FunctionType::get(Type::getVoidTy(ctx), false);

    Function *stub_func =
        Function::Create(func_ty, Function::InternalLinkage, "__strenc_decrypt_stub", m);
    stub_func->setCallingConv(CallingConv::C);

    BasicBlock *bb = BasicBlock::Create(ctx, "entry", stub_func);
    IRBuilder<> builder(bb);

    Type *i8_ptr_ty = PointerType::getUnqual(Type::getInt8Ty(ctx));
    Type *i32_ty = Type::getInt32Ty(ctx);
    Type *i8_ty = Type::getInt8Ty(ctx);

    for (EncryptedString &enc_str : strings)
    {
        Value *str_ptr;

        if (!enc_str.is_struct)
        {
            // Simple string: cast global to i8*
            str_ptr = builder.CreatePointerCast(enc_str.global, i8_ptr_ty);
        }
        else
        {
            // Struct member: GEP to get member pointer
            Value *member_ptr = builder.CreateStructGEP(
                enc_str.global->getValueType(), enc_str.global, enc_str.struct_index);
            str_ptr = builder.CreatePointerCast(member_ptr, i8_ptr_ty);
        }

        Value *len_val = ConstantInt::get(i32_ty, enc_str.length);
        Value *key_val = ConstantInt::get(i8_ty, enc_str.key);

        builder.CreateCall(decrypt_func, {str_ptr, len_val, key_val});
    }

    builder.CreateRetVoid();

    return stub_func;
}

// Injects a call to the decrypt stub at program entry
void StringEncryption::InjectDecryptStubCall(Module &m, Function *decrypt_stub)
{
    // Try to find main function
    Function *main_func = m.getFunction("main");
    if (!main_func || main_func->isDeclaration())
    {
        // Try _main (some platforms)
        main_func = m.getFunction("_main");
    }

    if (main_func && !main_func->isDeclaration())
    {
        // Insert call at the beginning of main
        BasicBlock &entry = main_func->getEntryBlock();
        BasicBlock *new_entry =
            BasicBlock::Create(m.getContext(), "strenc_init", main_func, &entry);

        IRBuilder<> builder(new_entry);
        builder.CreateCall(decrypt_stub);
        builder.CreateBr(&entry);

        Logger::Info("StringEncryption: Injected decryption call into main()");
        return;
    }

    // If no main, try to use global constructors
    // Create a constructor function that calls the decrypt stub
    LLVMContext &ctx = m.getContext();
    FunctionType *ctor_ty = FunctionType::get(Type::getVoidTy(ctx), false);

    Function *ctor_func =
        Function::Create(ctor_ty, Function::InternalLinkage, "__strenc_ctor", m);

    BasicBlock *bb = BasicBlock::Create(ctx, "entry", ctor_func);
    IRBuilder<> builder(bb);
    builder.CreateCall(decrypt_stub);
    builder.CreateRetVoid();

    // Add to global constructors with high priority (runs early)
    appendToGlobalCtors(m, ctor_func, 0);

    Logger::Info("StringEncryption: Added decryption as global constructor");
}
