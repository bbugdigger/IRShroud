#include <passes/JunkCodeInsertion.h>
#include <core/IRShroudMetaData.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <utils/FunctionUtils.h>
#include <utils/Logger.h>
#include <utils/Random.h>
#include <map>
#include <vector>

void JunkCodeInsertion::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    if (f.isDeclaration())
        return;

    // Skip our own junk functions
    if (f.getName().starts_with("__junk_"))
        return;

    int iterations = options->Get("PassIterations");
    int density = options->Get("JunkCodeInsertion.Density");
    int max_ops = options->Get("JunkCodeInsertion.MaxJunkOps");

    // Set defaults
    if (density == 0)
        density = 30;
    if (max_ops == 0)
        max_ops = 5;

    for (int iter = 0; iter < iterations; iter++)
    {
        // Collect insertion points first to avoid iterator invalidation
        std::vector<Instruction *> insertion_points;

        for (BasicBlock &bb : f)
        {
            for (Instruction &inst : bb)
            {
                // Skip terminators, PHI nodes, and landing pads
                if (inst.isTerminator() || isa<PHINode>(&inst) ||
                    isa<LandingPadInst>(&inst))
                    continue;

                // Random chance to insert junk after this instruction
                if (Random::Chance(density))
                {
                    insertion_points.push_back(&inst);
                }
            }
        }

        // Insert junk at collected points
        for (Instruction *inst : insertion_points)
        {
            // Get insertion point after the instruction
            BasicBlock::iterator it(inst);
            ++it;

            // Skip if we're at the end or at a terminator
            if (it == inst->getParent()->end())
                continue;

            IRBuilder<> builder(&*it);

            // Randomly select junk type (0-4)
            int junk_type = Random::IntRanged(0, 4);

            switch (junk_type)
            {
            case 0:
                GenerateDeadArithmetic(builder, max_ops);
                break;
            case 1:
                GenerateOpaquePredicate(builder, *inst->getParent());
                break;
            case 2:
                GenerateFakeFunctionCall(builder, f.getParent());
                break;
            case 3:
                GenerateDeadStore(builder);
                break;
            case 4:
                GenerateFakeLoop(builder, f);
                break;
            }
        }
    }

    Logger::Info("JunkCodeInsertion: Inserted junk code into {}", f.getName().str());
}

void JunkCodeInsertion::RegisterFromAnnotation(Function &f,
                                                IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"JunkCodeInsertion.Density", args->NextOrDefault(30)},
        {"JunkCodeInsertion.MaxJunkOps", args->NextOrDefault(5)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

// Generate dead arithmetic operations that compute values never used
void JunkCodeInsertion::GenerateDeadArithmetic(IRBuilder<> &builder, int max_ops)
{
    LLVMContext &ctx = builder.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    int num_ops = Random::IntRanged(2, max_ops);

    // Start with a random constant
    Value *current = builder.getInt32(Random::UInt32());

    for (int i = 0; i < num_ops; i++)
    {
        uint32_t rand_const = Random::UInt32();
        int op_type = Random::IntRanged(0, 5);

        switch (op_type)
        {
        case 0: // Add
            current = builder.CreateAdd(current, builder.getInt32(rand_const),
                                        "junk.add");
            break;
        case 1: // Sub
            current = builder.CreateSub(current, builder.getInt32(rand_const),
                                        "junk.sub");
            break;
        case 2: // Xor
            current = builder.CreateXor(current, builder.getInt32(rand_const),
                                        "junk.xor");
            break;
        case 3: // Mul
            current = builder.CreateMul(current, builder.getInt32(rand_const | 1),
                                        "junk.mul"); // Ensure non-zero
            break;
        case 4: // Shl
            current = builder.CreateShl(current, rand_const % 31 + 1, "junk.shl");
            break;
        case 5: // Lshr
            current = builder.CreateLShr(current, rand_const % 31 + 1, "junk.lshr");
            break;
        }
    }

    // The final value 'current' is never used - it's dead code
    // LLVM won't optimize it away if we're at -O0 or if other passes run first
}

// Generate opaque predicates - conditions that always evaluate the same way
// but are hard to statically analyze
void JunkCodeInsertion::GenerateOpaquePredicate(IRBuilder<> &builder,
                                                 BasicBlock &bb)
{
    LLVMContext &ctx = builder.getContext();
    Function *f = bb.getParent();
    Type *i32 = Type::getInt32Ty(ctx);

    // Get a "random" value - use a global variable for unpredictability
    Module *m = f->getParent();
    GlobalVariable *opaque_var = m->getGlobalVariable("__opaque_var");
    if (!opaque_var)
    {
        opaque_var = new GlobalVariable(
            *m, i32, false, GlobalValue::PrivateLinkage,
            builder.getInt32(Random::UInt32()), "__opaque_var");
    }

    Value *x = builder.CreateLoad(i32, opaque_var, "opaque.x");

    // Choose an opaque predicate type
    int pred_type = Random::IntRanged(0, 3);
    Value *cond;

    switch (pred_type)
    {
    case 0:
    {
        // x * (x + 1) is always even (product of consecutive integers)
        // So: (x * (x + 1)) & 1 == 0 is ALWAYS TRUE
        Value *x_plus_1 = builder.CreateAdd(x, builder.getInt32(1), "opaque.x1");
        Value *product = builder.CreateMul(x, x_plus_1, "opaque.prod");
        Value *mod2 = builder.CreateAnd(product, builder.getInt32(1), "opaque.mod2");
        cond = builder.CreateICmpEQ(mod2, builder.getInt32(0), "opaque.cond");
        break;
    }
    case 1:
    {
        // x^2 >= 0 is always true for any integer (in unsigned comparison)
        Value *x_squared = builder.CreateMul(x, x, "opaque.sq");
        cond = builder.CreateICmpSGE(x_squared, builder.getInt32(0), "opaque.cond");
        break;
    }
    case 2:
    {
        // (x | 1) != 0 is always true
        Value *x_or_1 = builder.CreateOr(x, builder.getInt32(1), "opaque.or1");
        cond = builder.CreateICmpNE(x_or_1, builder.getInt32(0), "opaque.cond");
        break;
    }
    case 3:
    {
        // x - x == 0 is always true
        Value *x_minus_x = builder.CreateSub(x, x, "opaque.zero");
        cond = builder.CreateICmpEQ(x_minus_x, builder.getInt32(0), "opaque.cond");
        break;
    }
    }

    // Split the basic block and create a fake branch
    Instruction *split_point = &*builder.GetInsertPoint();
    BasicBlock *current_bb = split_point->getParent();

    // Create continuation block (where real code goes)
    BasicBlock *cont_bb =
        current_bb->splitBasicBlock(split_point, "opaque.cont");

    // Create dead block (unreachable junk code)
    BasicBlock *dead_bb = BasicBlock::Create(ctx, "opaque.dead", f, cont_bb);

    // Remove the unconditional branch created by splitBasicBlock
    current_bb->getTerminator()->eraseFromParent();

    // Create conditional branch: always goes to cont_bb (cond is always true)
    IRBuilder<> br_builder(current_bb);
    br_builder.CreateCondBr(cond, cont_bb, dead_bb);

    // Fill dead block with junk and branch to cont
    IRBuilder<> dead_builder(dead_bb);
    
    // Add some dead arithmetic in the dead block
    Value *junk = dead_builder.getInt32(Random::UInt32());
    junk = dead_builder.CreateXor(junk, dead_builder.getInt32(Random::UInt32()));
    junk = dead_builder.CreateAdd(junk, dead_builder.getInt32(Random::UInt32()));
    
    dead_builder.CreateBr(cont_bb);
}

// Create and call fake functions that do nothing meaningful
void JunkCodeInsertion::GenerateFakeFunctionCall(IRBuilder<> &builder, Module *m)
{
    // Get or create a junk function
    int func_idx = Random::IntRanged(0, 4);
    Function *junk_fn = GetOrCreateJunkFunction(m, func_idx);

    // Call it
    builder.CreateCall(junk_fn);
}

Function *JunkCodeInsertion::GetOrCreateJunkFunction(Module *m, int index)
{
    std::string fn_name = "__junk_fn_" + std::to_string(index);

    // Check if already exists
    if (Function *existing = m->getFunction(fn_name))
        return existing;

    LLVMContext &ctx = m->getContext();

    // Create void() function
    FunctionType *fn_ty = FunctionType::get(Type::getVoidTy(ctx), false);
    Function *fn =
        Function::Create(fn_ty, GlobalValue::InternalLinkage, fn_name, m);

    // Mark as noinline to prevent optimization
    fn->addFnAttr(Attribute::NoInline);
    fn->addFnAttr(Attribute::OptimizeNone);

    BasicBlock *entry = BasicBlock::Create(ctx, "entry", fn);
    IRBuilder<> builder(entry);

    // Add some meaningless operations
    Type *i32 = Type::getInt32Ty(ctx);
    AllocaInst *local = builder.CreateAlloca(i32, nullptr, "junk.local");

    Value *val = builder.getInt32(Random::UInt32());
    for (int i = 0; i < 3; i++)
    {
        val = builder.CreateXor(val, builder.getInt32(Random::UInt32()));
        builder.CreateStore(val, local);
        val = builder.CreateLoad(i32, local);
    }

    builder.CreateRetVoid();

    return fn;
}

// Generate dead stores - allocate and write to memory that's never read
void JunkCodeInsertion::GenerateDeadStore(IRBuilder<> &builder)
{
    LLVMContext &ctx = builder.getContext();
    Type *i32 = Type::getInt32Ty(ctx);
    Type *i64 = Type::getInt64Ty(ctx);

    // Create alloca at function entry for cleaner IR
    Function *f = builder.GetInsertBlock()->getParent();
    IRBuilder<> alloca_builder(&f->getEntryBlock().front());

    int var_type = Random::IntRanged(0, 2);
    AllocaInst *alloca_inst;

    switch (var_type)
    {
    case 0:
        alloca_inst = alloca_builder.CreateAlloca(i32, nullptr, "dead.var32");
        builder.CreateStore(builder.getInt32(Random::UInt32()), alloca_inst);
        break;
    case 1:
        alloca_inst = alloca_builder.CreateAlloca(i64, nullptr, "dead.var64");
        builder.CreateStore(builder.getInt64(Random::UInt32()), alloca_inst);
        break;
    case 2:
    {
        // Array of integers
        ArrayType *arr_ty = ArrayType::get(i32, 4);
        alloca_inst = alloca_builder.CreateAlloca(arr_ty, nullptr, "dead.arr");
        for (int i = 0; i < 4; i++)
        {
            Value *gep = builder.CreateConstGEP2_32(arr_ty, alloca_inst, 0, i);
            builder.CreateStore(builder.getInt32(Random::UInt32()), gep);
        }
        break;
    }
    }
}

// Generate fake loops that execute 0 times or compute unused results
void JunkCodeInsertion::GenerateFakeLoop(IRBuilder<> &builder, Function &f)
{
    LLVMContext &ctx = builder.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    Instruction *insert_point = &*builder.GetInsertPoint();
    BasicBlock *current_bb = insert_point->getParent();

    // Split to create space for the loop
    BasicBlock *after_bb =
        current_bb->splitBasicBlock(insert_point, "fakeloop.after");

    // Remove the unconditional branch
    current_bb->getTerminator()->eraseFromParent();

    // Create loop blocks
    BasicBlock *header_bb = BasicBlock::Create(ctx, "fakeloop.header", &f, after_bb);
    BasicBlock *body_bb = BasicBlock::Create(ctx, "fakeloop.body", &f, after_bb);

    // Branch from current block to loop header
    IRBuilder<> entry_builder(current_bb);
    entry_builder.CreateBr(header_bb);

    // Loop header with PHI node
    IRBuilder<> header_builder(header_bb);
    PHINode *counter = header_builder.CreatePHI(i32, 2, "fakeloop.i");
    counter->addIncoming(header_builder.getInt32(0), current_bb);

    // Loop condition - choose between zero-iteration or bounded
    int loop_type = Random::IntRanged(0, 1);
    Value *cond;

    if (loop_type == 0)
    {
        // Zero-iteration loop: i < 0 is always false when starting from 0
        cond = header_builder.CreateICmpSLT(counter, header_builder.getInt32(0),
                                            "fakeloop.cond");
    }
    else
    {
        // Very small bounded loop (1-3 iterations) - result unused
        int bound = Random::IntRanged(1, 3);
        cond = header_builder.CreateICmpSLT(counter, header_builder.getInt32(bound),
                                            "fakeloop.cond");
    }

    header_builder.CreateCondBr(cond, body_bb, after_bb);

    // Loop body - do some junk computation
    IRBuilder<> body_builder(body_bb);

    Value *junk = body_builder.CreateMul(counter, body_builder.getInt32(Random::UInt32()));
    junk = body_builder.CreateAdd(junk, body_builder.getInt32(Random::UInt32()));

    Value *next_i =
        body_builder.CreateAdd(counter, body_builder.getInt32(1), "fakeloop.next");
    counter->addIncoming(next_i, body_bb);

    body_builder.CreateBr(header_bb);
}
