#include <passes/BogusControlFlow.h>
#include <passes/JunkCodeInsertion.h>
#include <core/IRShroudMetaData.h>
#include <utils/FunctionUtils.h>
#include <utils/Logger.h>
#include <utils/Random.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/ValueMapper.h>
#include <map>
#include <vector>

// Static map to store opaque local variables per function
static std::map<Function *, AllocaInst *> opaque_locals;

void BogusControlFlow::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    if (f.isDeclaration())
        return;

    // Skip junk functions
    if (f.getName().starts_with("__junk_"))
        return;

    // Get options
    int iterations = options->Get("PassIterations");
    int pattern = options->Get("BogusControlFlow.Pattern");
    int chance = options->Get("BogusControlFlow.Chance");
    int depth = options->Get("BogusControlFlow.Depth");
    int branch_count = options->Get("BogusControlFlow.BranchCount");
    int insert_junk = options->Get("BogusControlFlow.InsertJunk");

    // Set defaults
    if (iterations == 0)
        iterations = 1;
    if (pattern == 0 && options->Get("BogusControlFlow.Pattern") == 0)
        pattern = static_cast<int>(BCFPattern::Random);
    if (chance == 0)
        chance = 30;
    if (depth == 0)
        depth = 2;
    if (branch_count == 0)
        branch_count = 3;
    // insert_junk defaults to true (1) unless explicitly set to 0

    bool do_insert_junk = (insert_junk != 0);

    // Clear opaque local for this function
    opaque_locals.erase(&f);

    for (int iter = 0; iter < iterations; iter++)
    {
        // Prepare function: demote PHI nodes to avoid complications
        FunctionUtils::DemotePHIToStack(f);

        // Collect candidate blocks (skip entry block and blocks with special properties)
        std::vector<BasicBlock *> candidate_blocks;

        for (BasicBlock &bb : f)
        {
            // Skip entry block
            if (&bb == &f.getEntryBlock())
                continue;

            // Skip blocks with landing pads or exception handling
            if (bb.isLandingPad() || bb.isEHPad())
                continue;

            // Skip blocks that are too small (less than 2 instructions)
            if (bb.size() < 2)
                continue;

            // Skip blocks that only contain a terminator
            if (bb.getFirstNonPHI() == bb.getTerminator())
                continue;

            // Random chance to select this block
            if (Random::Chance(chance))
            {
                candidate_blocks.push_back(&bb);
            }
        }

        // Apply BCF patterns to selected blocks
        for (BasicBlock *bb : candidate_blocks)
        {
            BCFPattern chosen_pattern = static_cast<BCFPattern>(pattern);

            // If random pattern, choose one
            if (chosen_pattern == BCFPattern::Random)
            {
                chosen_pattern = static_cast<BCFPattern>(Random::IntRanged(0, 4));
            }

            switch (chosen_pattern)
            {
            case BCFPattern::IfElse:
                ApplyIfElsePattern(bb, f, do_insert_junk);
                break;
            case BCFPattern::IfElseIf:
                ApplyIfElseIfPattern(bb, f, branch_count, do_insert_junk);
                break;
            case BCFPattern::WhileLoop:
                ApplyWhilePattern(bb, f, do_insert_junk);
                break;
            case BCFPattern::DoWhile:
                ApplyDoWhilePattern(bb, f, do_insert_junk);
                break;
            case BCFPattern::NestedWhile:
                ApplyNestedWhilePattern(bb, f, depth, do_insert_junk);
                break;
            default:
                ApplyIfElsePattern(bb, f, do_insert_junk);
                break;
            }
        }
    }

    // Ensure allocas are in entry block
    FunctionUtils::EnsureAllocasInEntryBlocks(f);

    Logger::Info("BogusControlFlow: Obfuscated function {}", f.getName().str());
}

void BogusControlFlow::RegisterFromAnnotation(Function &f, IRShroudAnnotationArgs *args)
{
    // Annotation format: bcf:iterations,pattern,chance,depth,branchCount,insertJunk
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"BogusControlFlow.Pattern", args->NextOrDefault(static_cast<int>(BCFPattern::Random))},
        {"BogusControlFlow.Chance", args->NextOrDefault(30)},
        {"BogusControlFlow.Depth", args->NextOrDefault(2)},
        {"BogusControlFlow.BranchCount", args->NextOrDefault(3)},
        {"BogusControlFlow.InsertJunk", args->NextOrDefault(1)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

// ============================================================================
// Pattern Implementations
// ============================================================================

void BogusControlFlow::ApplyIfElsePattern(BasicBlock *bb, Function &f, bool insertJunk)
{
    LLVMContext &ctx = f.getContext();

    // Split the block: create entry point before the original code
    // We need to split at the first non-PHI instruction
    Instruction *split_point = bb->getFirstNonPHI();
    if (!split_point || split_point == bb->getTerminator())
        return;

    // Create altered (fake) block - this is a clone that will never execute
    BasicBlock *altered_block = CloneBasicBlock(bb, f, "bcf.altered");

    if (insertJunk)
    {
        InsertJunkInBlock(altered_block, 5);
    }

    // Create the entry block for the condition
    BasicBlock *cond_block = BasicBlock::Create(ctx, "bcf.cond", &f, bb);

    // Move all predecessors of bb to point to cond_block
    std::vector<BasicBlock *> predecessors;
    for (auto it = pred_begin(bb); it != pred_end(bb); ++it)
    {
        predecessors.push_back(*it);
    }

    for (BasicBlock *pred : predecessors)
    {
        Instruction *term = pred->getTerminator();
        term->replaceUsesOfWith(bb, cond_block);
    }

    // Build the condition in cond_block
    IRBuilder<> builder(cond_block);
    Value *opaque_cond = CreateOpaquePredicate(builder, f, true); // Always true

    // Branch: if true -> original block (bb), if false -> altered (never taken)
    builder.CreateCondBr(opaque_cond, bb, altered_block);

    // Both altered block and original block converge at the same exit
    // The altered block's terminator already points to the correct successor
    // because it was cloned from the original
}

void BogusControlFlow::ApplyIfElseIfPattern(BasicBlock *bb, Function &f, int branchCount,
                                             bool insertJunk)
{
    LLVMContext &ctx = f.getContext();

    if (branchCount < 2)
        branchCount = 2;

    // Create multiple altered blocks
    std::vector<BasicBlock *> altered_blocks;
    for (int i = 0; i < branchCount - 1; i++)
    {
        BasicBlock *altered = CloneBasicBlock(bb, f, "bcf.altered." + std::to_string(i));
        if (insertJunk)
        {
            InsertJunkInBlock(altered, 5);
        }
        altered_blocks.push_back(altered);
    }

    // Collect predecessors before modifying CFG
    std::vector<BasicBlock *> predecessors;
    for (auto it = pred_begin(bb); it != pred_end(bb); ++it)
    {
        predecessors.push_back(*it);
    }

    // Create cascading condition blocks
    std::vector<BasicBlock *> cond_blocks;
    for (int i = 0; i < branchCount - 1; i++)
    {
        BasicBlock *cond = BasicBlock::Create(ctx, "bcf.cond." + std::to_string(i), &f, bb);
        cond_blocks.push_back(cond);
    }

    // Redirect predecessors to first condition block
    for (BasicBlock *pred : predecessors)
    {
        Instruction *term = pred->getTerminator();
        term->replaceUsesOfWith(bb, cond_blocks[0]);
    }

    // Build the cascading if-else-if structure
    // cond0: if(true) -> original, else -> cond1
    // cond1: if(true) -> altered0, else -> cond2
    // ...
    // condN-1: if(true) -> alteredN-2, else -> alteredN-1

    for (int i = 0; i < (int)cond_blocks.size(); i++)
    {
        IRBuilder<> builder(cond_blocks[i]);
        Value *cond = CreateOpaquePredicate(builder, f, true); // Always true

        BasicBlock *true_target;
        BasicBlock *false_target;

        if (i == 0)
        {
            // First condition: true -> original, false -> next cond (or first altered)
            true_target = bb;
            false_target = (cond_blocks.size() > 1) ? cond_blocks[1] : altered_blocks[0];
        }
        else if (i == (int)cond_blocks.size() - 1)
        {
            // Last condition: true -> last-1 altered, false -> last altered
            true_target = altered_blocks[i - 1];
            false_target = altered_blocks[i];
        }
        else
        {
            // Middle conditions: true -> altered[i-1], false -> next cond
            true_target = altered_blocks[i - 1];
            false_target = cond_blocks[i + 1];
        }

        builder.CreateCondBr(cond, true_target, false_target);
    }
}

void BogusControlFlow::ApplyWhilePattern(BasicBlock *bb, Function &f, bool insertJunk)
{
    LLVMContext &ctx = f.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    // Create: entry -> loop_header -> loop_body (original) -> loop_end
    // Loop executes exactly once using counter variable

    // Collect predecessors
    std::vector<BasicBlock *> predecessors;
    for (auto it = pred_begin(bb); it != pred_end(bb); ++it)
    {
        predecessors.push_back(*it);
    }

    // Create loop header block
    BasicBlock *loop_header = BasicBlock::Create(ctx, "bcf.while.header", &f, bb);

    // Create loop counter allocation in entry block
    IRBuilder<> alloca_builder(&f.getEntryBlock().front());
    AllocaInst *counter = alloca_builder.CreateAlloca(i32, nullptr, "bcf.while.counter");

    // Redirect predecessors to loop header
    for (BasicBlock *pred : predecessors)
    {
        Instruction *term = pred->getTerminator();
        term->replaceUsesOfWith(bb, loop_header);
    }

    // Initialize counter before any predecessor's branch
    // We'll do this in the loop header
    IRBuilder<> header_builder(loop_header);

    // Load counter and check condition
    // First time: counter is uninitialized, but we use a different approach
    // Use a PHI to track iteration count

    // Actually, let's use a simpler approach: store 0, check < 1, increment
    // This needs an initialization block

    // Create init block
    BasicBlock *init_block = BasicBlock::Create(ctx, "bcf.while.init", &f, loop_header);

    // Re-redirect predecessors to init block
    for (BasicBlock *pred : predecessors)
    {
        Instruction *term = pred->getTerminator();
        term->replaceUsesOfWith(loop_header, init_block);
    }

    // Init block: initialize counter to 0 and jump to header
    IRBuilder<> init_builder(init_block);
    init_builder.CreateStore(init_builder.getInt32(0), counter);
    init_builder.CreateBr(loop_header);

    // Loop header: check counter < 1
    Value *counter_val = header_builder.CreateLoad(i32, counter, "bcf.while.i");
    Value *cond = header_builder.CreateICmpSLT(counter_val, header_builder.getInt32(1),
                                                "bcf.while.cond");

    // Get or create the exit point (successor of original block)
    BasicBlock *exit_block = nullptr;
    Instruction *orig_term = bb->getTerminator();
    if (auto *br = dyn_cast<BranchInst>(orig_term))
    {
        if (br->isUnconditional())
        {
            exit_block = br->getSuccessor(0);
        }
    }

    if (!exit_block)
    {
        // Create a new exit block if needed
        exit_block = BasicBlock::Create(ctx, "bcf.while.exit", &f);
        IRBuilder<> exit_builder(exit_block);
        exit_builder.CreateUnreachable(); // Will be fixed up later
    }

    header_builder.CreateCondBr(cond, bb, exit_block);

    // At the end of the original block (bb), increment counter and jump back to header
    // We need to modify the terminator
    if (auto *br = dyn_cast<BranchInst>(orig_term))
    {
        if (br->isUnconditional())
        {
            // Remove original terminator
            BasicBlock *orig_succ = br->getSuccessor(0);
            br->eraseFromParent();

            // Add counter increment and loop back
            IRBuilder<> bb_builder(bb);
            Value *curr_count = bb_builder.CreateLoad(i32, counter, "bcf.while.curr");
            Value *next_count = bb_builder.CreateAdd(curr_count, bb_builder.getInt32(1),
                                                      "bcf.while.next");
            bb_builder.CreateStore(next_count, counter);
            bb_builder.CreateBr(loop_header);

            // The exit path from header should go to original successor
            // Update the header's false branch
            header_builder.SetInsertPoint(loop_header->getTerminator());
            loop_header->getTerminator()->replaceUsesOfWith(exit_block, orig_succ);

            // Remove temporary exit block if it was created
            if (exit_block->getTerminator() && isa<UnreachableInst>(exit_block->getTerminator()))
            {
                exit_block->eraseFromParent();
            }
        }
    }

    // Insert junk in the loop body
    if (insertJunk)
    {
        InsertJunkInBlock(bb, 3);
    }
}

void BogusControlFlow::ApplyDoWhilePattern(BasicBlock *bb, Function &f, bool insertJunk)
{
    LLVMContext &ctx = f.getContext();

    // do-while pattern: execute block once, then check condition (always false)
    // Structure: predecessors -> bb -> check_block -> exit

    // Get the original terminator and its successor
    Instruction *orig_term = bb->getTerminator();
    BasicBlock *orig_succ = nullptr;

    if (auto *br = dyn_cast<BranchInst>(orig_term))
    {
        if (br->isUnconditional())
        {
            orig_succ = br->getSuccessor(0);
        }
        else
        {
            // Conditional branch - don't modify
            return;
        }
    }
    else
    {
        // Not a branch - don't modify
        return;
    }

    // Create check block
    BasicBlock *check_block = BasicBlock::Create(ctx, "bcf.dowhile.check", &f, orig_succ);

    // Modify original block to jump to check block instead
    orig_term->replaceUsesOfWith(orig_succ, check_block);

    // Build check block: condition is always false, so we always exit
    IRBuilder<> check_builder(check_block);
    Value *cond = CreateOpaquePredicate(check_builder, f, false); // Always false

    // If condition true (never), loop back to bb; otherwise go to original successor
    check_builder.CreateCondBr(cond, bb, orig_succ);

    // Insert junk
    if (insertJunk)
    {
        InsertJunkInBlock(bb, 3);
        InsertJunkInBlock(check_block, 2);
    }
}

void BogusControlFlow::ApplyNestedWhilePattern(BasicBlock *bb, Function &f, int depth,
                                                 bool insertJunk)
{
    LLVMContext &ctx = f.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    if (depth < 1)
        depth = 1;
    if (depth > 5)
        depth = 5; // Limit depth to avoid excessive code growth

    // Collect predecessors
    std::vector<BasicBlock *> predecessors;
    for (auto it = pred_begin(bb); it != pred_end(bb); ++it)
    {
        predecessors.push_back(*it);
    }

    // Get original successor
    Instruction *orig_term = bb->getTerminator();
    BasicBlock *orig_succ = nullptr;

    if (auto *br = dyn_cast<BranchInst>(orig_term))
    {
        if (br->isUnconditional())
        {
            orig_succ = br->getSuccessor(0);
        }
        else
        {
            return; // Skip conditional branches
        }
    }
    else
    {
        return;
    }

    // Create counters for each nesting level
    std::vector<AllocaInst *> counters;
    IRBuilder<> alloca_builder(&f.getEntryBlock().front());
    for (int i = 0; i < depth; i++)
    {
        AllocaInst *cnt = alloca_builder.CreateAlloca(i32, nullptr,
                                                       "bcf.nested.cnt." + std::to_string(i));
        counters.push_back(cnt);
    }

    // Create initialization block
    BasicBlock *init_block = BasicBlock::Create(ctx, "bcf.nested.init", &f, bb);

    // Redirect predecessors to init block
    for (BasicBlock *pred : predecessors)
    {
        pred->getTerminator()->replaceUsesOfWith(bb, init_block);
    }

    // Initialize all counters to 0
    IRBuilder<> init_builder(init_block);
    for (AllocaInst *cnt : counters)
    {
        init_builder.CreateStore(init_builder.getInt32(0), cnt);
    }

    // Create header blocks for each nesting level
    std::vector<BasicBlock *> headers;
    for (int i = 0; i < depth; i++)
    {
        BasicBlock *header = BasicBlock::Create(ctx, "bcf.nested.header." + std::to_string(i),
                                                 &f, bb);
        headers.push_back(header);
    }

    // Connect init to first header
    init_builder.CreateBr(headers[0]);

    // Build each nesting level
    for (int i = 0; i < depth; i++)
    {
        IRBuilder<> header_builder(headers[i]);

        // Load counter and check < 1
        Value *cnt_val = header_builder.CreateLoad(i32, counters[i], "bcf.nested.i");
        Value *cond = header_builder.CreateICmpSLT(cnt_val, header_builder.getInt32(1),
                                                    "bcf.nested.cond");

        BasicBlock *body_target;
        BasicBlock *exit_target;

        if (i == depth - 1)
        {
            // Innermost level: body is the original block
            body_target = bb;
            exit_target = (i > 0) ? headers[i - 1] : orig_succ;
        }
        else
        {
            // Outer levels: body is next header
            body_target = headers[i + 1];
            exit_target = (i > 0) ? headers[i - 1] : orig_succ;
        }

        // If this is not the outermost, we need to create increment blocks
        if (i == depth - 1)
        {
            header_builder.CreateCondBr(cond, body_target, orig_succ);
        }
        else
        {
            // Create an increment block for when inner loop exits
            BasicBlock *inc_block = BasicBlock::Create(ctx,
                                                        "bcf.nested.inc." + std::to_string(i),
                                                        &f, headers[i + 1]);
            IRBuilder<> inc_builder(inc_block);

            // Increment this level's counter
            Value *curr = inc_builder.CreateLoad(i32, counters[i], "bcf.nested.curr");
            Value *next = inc_builder.CreateAdd(curr, inc_builder.getInt32(1), "bcf.nested.next");
            inc_builder.CreateStore(next, counters[i]);
            inc_builder.CreateBr(headers[i]);

            header_builder.CreateCondBr(cond, body_target, exit_target);

            // The inner header needs to jump to this increment block when done
            // We'll handle this by modifying where the innermost loop goes
        }
    }

    // Modify the original block terminator to increment innermost counter and loop back
    orig_term->eraseFromParent();
    IRBuilder<> bb_builder(bb);

    // Increment innermost counter
    Value *inner_cnt = bb_builder.CreateLoad(i32, counters[depth - 1], "bcf.nested.inner");
    Value *inner_next = bb_builder.CreateAdd(inner_cnt, bb_builder.getInt32(1),
                                              "bcf.nested.inner.next");
    bb_builder.CreateStore(inner_next, counters[depth - 1]);

    // Jump back to innermost header
    bb_builder.CreateBr(headers[depth - 1]);

    // Now we need to handle the exit path through all levels
    // When innermost counter >= 1, we exit to second-innermost increment, etc.

    // For simplicity with multiple levels, we use a cascading exit:
    // Each header, when count >= 1, increments the outer counter and resets this one

    // Rebuild headers with proper exit logic
    for (int i = depth - 1; i >= 0; i--)
    {
        // Clear the header block first
        BasicBlock *header = headers[i];

        // The terminator was already set, but we need to update exit targets
        if (i > 0 && i < depth - 1)
        {
            Instruction *term = header->getTerminator();
            if (auto *br = dyn_cast<BranchInst>(term))
            {
                if (br->isConditional())
                {
                    // Exit should go to outer level's increment block
                    // This is complex, so for now we accept the simple structure
                }
            }
        }
    }

    // Insert junk
    if (insertJunk)
    {
        InsertJunkInBlock(bb, 3);
        for (BasicBlock *header : headers)
        {
            InsertJunkInBlock(header, 2);
        }
    }
}

// ============================================================================
// Core Utilities
// ============================================================================

BasicBlock *BogusControlFlow::CloneBasicBlock(BasicBlock *bb, Function &f,
                                               const std::string &name)
{
    LLVMContext &ctx = f.getContext();

    // Create new block
    BasicBlock *clone = BasicBlock::Create(ctx, name, &f);

    // Value mapping for cloned instructions
    ValueToValueMapTy vmap;

    // Clone each instruction
    for (Instruction &inst : *bb)
    {
        // Skip PHI nodes - they need special handling
        if (isa<PHINode>(&inst))
            continue;

        Instruction *new_inst = inst.clone();

        // Only set name if the instruction produces a value (non-void type)
        // and the original instruction has a name
        if (!inst.getType()->isVoidTy() && inst.hasName())
        {
            new_inst->setName(inst.getName() + ".bcf");
        }

        // Insert at end of clone block (before terminator if exists, or at end)
        new_inst->insertInto(clone, clone->end());
        vmap[&inst] = new_inst;
    }

    // Remap operands
    for (Instruction &inst : *clone)
    {
        RemapInstruction(&inst, vmap, RF_NoModuleLevelChanges | RF_IgnoreMissingLocals);
    }

    return clone;
}

Value *BogusControlFlow::CreateOpaquePredicate(IRBuilder<> &builder, Function &f,
                                                 bool alwaysTrue)
{
    LLVMContext &ctx = f.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    // Get or create a local variable for opaque predicates
    AllocaInst *opaque_var = GetOrCreateOpaqueLocal(f);

    // Load the opaque value
    Value *x = builder.CreateLoad(i32, opaque_var, "bcf.opaque.x");

    int pred_type = Random::IntRanged(0, 5);
    Value *cond;

    if (alwaysTrue)
    {
        switch (pred_type)
        {
        case 0:
        {
            // x * (x + 1) & 1 == 0 (consecutive product is always even)
            Value *x_plus_1 = builder.CreateAdd(x, builder.getInt32(1), "bcf.x1");
            Value *product = builder.CreateMul(x, x_plus_1, "bcf.prod");
            Value *mod2 = builder.CreateAnd(product, builder.getInt32(1), "bcf.mod2");
            cond = builder.CreateICmpEQ(mod2, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 1:
        {
            // x^2 >= 0 (square is non-negative in signed comparison)
            Value *x_squared = builder.CreateMul(x, x, "bcf.sq");
            cond = builder.CreateICmpSGE(x_squared, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 2:
        {
            // (x | 1) != 0 (OR with 1 is never zero)
            Value *x_or_1 = builder.CreateOr(x, builder.getInt32(1), "bcf.or1");
            cond = builder.CreateICmpNE(x_or_1, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 3:
        {
            // x - x == 0 (subtraction identity)
            Value *x_minus_x = builder.CreateSub(x, x, "bcf.zero");
            cond = builder.CreateICmpEQ(x_minus_x, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 4:
        {
            // (x ^ x) == 0 (XOR identity)
            Value *x_xor_x = builder.CreateXor(x, x, "bcf.xor");
            cond = builder.CreateICmpEQ(x_xor_x, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 5:
        {
            // ((x * 2) & 1) == 0 (even number)
            Value *x_times_2 = builder.CreateMul(x, builder.getInt32(2), "bcf.x2");
            Value *mod2 = builder.CreateAnd(x_times_2, builder.getInt32(1), "bcf.mod2");
            cond = builder.CreateICmpEQ(mod2, builder.getInt32(0), "bcf.cond");
            break;
        }
        default:
            cond = builder.getTrue();
            break;
        }
    }
    else
    {
        // Always FALSE predicates
        switch (pred_type % 4)
        {
        case 0:
        {
            // x * (x + 1) & 1 == 1 (never odd)
            Value *x_plus_1 = builder.CreateAdd(x, builder.getInt32(1), "bcf.x1");
            Value *product = builder.CreateMul(x, x_plus_1, "bcf.prod");
            Value *mod2 = builder.CreateAnd(product, builder.getInt32(1), "bcf.mod2");
            cond = builder.CreateICmpEQ(mod2, builder.getInt32(1), "bcf.cond");
            break;
        }
        case 1:
        {
            // (x | 1) == 0 (never zero)
            Value *x_or_1 = builder.CreateOr(x, builder.getInt32(1), "bcf.or1");
            cond = builder.CreateICmpEQ(x_or_1, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 2:
        {
            // (x ^ x) != 0 (XOR with self is always zero)
            Value *x_xor_x = builder.CreateXor(x, x, "bcf.xor");
            cond = builder.CreateICmpNE(x_xor_x, builder.getInt32(0), "bcf.cond");
            break;
        }
        case 3:
        {
            // x != x (always equal)
            cond = builder.CreateICmpNE(x, x, "bcf.cond");
            break;
        }
        default:
            cond = builder.getFalse();
            break;
        }
    }

    // Add some complexity: randomly transform the condition
    if (Random::Chance(30))
    {
        // Double negation: !(!(cond)) == cond
        Value *not_cond = builder.CreateNot(cond, "bcf.not1");
        cond = builder.CreateNot(not_cond, "bcf.not2");
    }

    return cond;
}

AllocaInst *BogusControlFlow::GetOrCreateOpaqueLocal(Function &f)
{
    // Check if we already have one for this function
    auto it = opaque_locals.find(&f);
    if (it != opaque_locals.end())
    {
        return it->second;
    }

    // Create new alloca at function entry
    LLVMContext &ctx = f.getContext();
    Type *i32 = Type::getInt32Ty(ctx);

    IRBuilder<> builder(&f.getEntryBlock().front());
    AllocaInst *alloca_inst = builder.CreateAlloca(i32, nullptr, "bcf.opaque.var");

    // Initialize with a "random" value (actually deterministic based on function address)
    // This makes it harder to analyze statically
    uint32_t init_val = Random::UInt32();
    builder.CreateStore(builder.getInt32(init_val), alloca_inst);

    opaque_locals[&f] = alloca_inst;
    return alloca_inst;
}

void BogusControlFlow::InsertJunkInBlock(BasicBlock *bb, int maxOps)
{
    // Find a safe insertion point (after PHIs and landing pads)
    Instruction *insert_point = bb->getFirstNonPHI();
    if (!insert_point || insert_point == bb->getTerminator())
        return;

    // Don't insert at terminators
    if (insert_point->isTerminator())
        return;

    IRBuilder<> builder(insert_point);

    // Randomly select junk type
    int junk_type = Random::IntRanged(0, 2);

    switch (junk_type)
    {
    case 0:
        JunkCodeInsertion::GenerateDeadArithmetic(builder, maxOps);
        break;
    case 1:
        JunkCodeInsertion::GenerateDeadStore(builder);
        break;
    case 2:
        JunkCodeInsertion::GenerateFakeFunctionCall(builder, bb->getModule());
        break;
    }
}
