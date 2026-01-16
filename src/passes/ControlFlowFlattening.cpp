#include <passes/ControlFlowFlattening.h>
#include <core/IRShroudMetaData.h>
#include <utils/FunctionUtils.h>
#include <utils/Random.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Transforms/Utils/Local.h>
#include <map>
#include <set>
#include <vector>

void ControlFlowFlattening::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    int iterations_count = options->Get("PassIterations");

    for (int i = 0; i < iterations_count; i++)
    {
        ObfuscateFunction(f);
    }
}

void ControlFlowFlattening::RegisterFromAnnotation(Function &f,
                                                    IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

void ControlFlowFlattening::ObfuscateFunction(Function &f)
{
    // Skip functions that are too small
    if (f.size() < 2)
        return;

    // Skip functions with exception handling
    if (FunctionUtils::HasCXXExceptions(f))
        return;

    // Prepare the function: convert switches to if-else chains and demote PHI nodes
    FunctionUtils::FlattenSwitches(f);
    FunctionUtils::DemotePHIToStack(f);

    LLVMContext &ctx = f.getContext();
    BasicBlock *entry_block = &f.getEntryBlock();

    // Collect all original blocks except entry
    std::vector<BasicBlock *> original_blocks;
    for (BasicBlock &bb : f)
    {
        if (&bb != entry_block)
        {
            original_blocks.push_back(&bb);
        }
    }

    // Need at least one block to flatten
    if (original_blocks.empty())
        return;

    // Assign random state values to each block
    std::map<BasicBlock *, uint64_t> block_states;
    std::set<uint64_t> used_states;

    for (BasicBlock *bb : original_blocks)
    {
        uint64_t state;
        do
        {
            state = Random::UInt64();
        } while (used_states.count(state));
        used_states.insert(state);
        block_states[bb] = state;
    }

    // Create state variable at the beginning of the entry block
    IRBuilder<> builder(&*entry_block->getFirstInsertionPt());
    Type *state_type = builder.getInt64Ty();
    AllocaInst *state_var = builder.CreateAlloca(state_type, nullptr, "cff.state");

    // Create the dispatcher block
    BasicBlock *dispatcher = BasicBlock::Create(ctx, "cff.dispatcher", &f);

    // Create the loop-back block that jumps to dispatcher
    BasicBlock *loop_end = BasicBlock::Create(ctx, "cff.loop_end", &f);

    // Build the switch statement in dispatcher
    builder.SetInsertPoint(dispatcher);
    Value *state_val = builder.CreateLoad(state_type, state_var, "cff.state.load");
    SwitchInst *switch_inst =
        builder.CreateSwitch(state_val, loop_end, original_blocks.size());

    for (BasicBlock *bb : original_blocks)
    {
        switch_inst->addCase(builder.getInt64(block_states[bb]), bb);
    }

    // Loop end block jumps back to dispatcher
    builder.SetInsertPoint(loop_end);
    builder.CreateBr(dispatcher);

    // Handle entry block terminator - set initial state based on original control flow
    Instruction *entry_term = entry_block->getTerminator();
    builder.SetInsertPoint(entry_term);

    if (auto *br = dyn_cast<BranchInst>(entry_term))
    {
        if (br->isUnconditional())
        {
            BasicBlock *target = br->getSuccessor(0);
            if (block_states.count(target))
            {
                builder.CreateStore(builder.getInt64(block_states[target]), state_var);
            }
            else
            {
                // Target is not in flattened blocks, use first block as default
                builder.CreateStore(builder.getInt64(block_states[original_blocks[0]]),
                                    state_var);
            }
            builder.CreateBr(dispatcher);
            entry_term->eraseFromParent();
        }
        else
        {
            // Conditional branch in entry - use select to choose initial state
            BasicBlock *true_bb = br->getSuccessor(0);
            BasicBlock *false_bb = br->getSuccessor(1);
            Value *cond = br->getCondition();

            bool true_in_map = block_states.count(true_bb);
            bool false_in_map = block_states.count(false_bb);

            if (true_in_map && false_in_map)
            {
                Value *selected = builder.CreateSelect(
                    cond, builder.getInt64(block_states[true_bb]),
                    builder.getInt64(block_states[false_bb]));
                builder.CreateStore(selected, state_var);
                builder.CreateBr(dispatcher);
                entry_term->eraseFromParent();
            }
            else if (true_in_map)
            {
                // Only true branch is flattened
                BasicBlock *state_update_block =
                    BasicBlock::Create(ctx, "cff.entry_state_update", &f);
                builder.SetInsertPoint(state_update_block);
                builder.CreateStore(builder.getInt64(block_states[true_bb]), state_var);
                builder.CreateBr(dispatcher);

                builder.SetInsertPoint(entry_term);
                builder.CreateCondBr(cond, state_update_block, false_bb);
                entry_term->eraseFromParent();
            }
            else if (false_in_map)
            {
                // Only false branch is flattened
                BasicBlock *state_update_block =
                    BasicBlock::Create(ctx, "cff.entry_state_update", &f);
                builder.SetInsertPoint(state_update_block);
                builder.CreateStore(builder.getInt64(block_states[false_bb]), state_var);
                builder.CreateBr(dispatcher);

                builder.SetInsertPoint(entry_term);
                builder.CreateCondBr(cond, true_bb, state_update_block);
                entry_term->eraseFromParent();
            }
            // If neither is in map, leave as is (shouldn't happen normally)
        }
    }
    else
    {
        // Non-branch terminator (return, etc.) - store default state and branch
        builder.CreateStore(builder.getInt64(block_states[original_blocks[0]]),
                            state_var);
        builder.CreateBr(dispatcher);
        // Don't erase - keep original terminator behavior
    }

    // Modify terminators of original blocks to update state and jump to loop_end
    for (BasicBlock *bb : original_blocks)
    {
        Instruction *term = bb->getTerminator();

        if (auto *br = dyn_cast<BranchInst>(term))
        {
            builder.SetInsertPoint(term);

            if (br->isUnconditional())
            {
                BasicBlock *target = br->getSuccessor(0);

                // Check if target is one of our flattened blocks
                if (block_states.count(target))
                {
                    builder.CreateStore(builder.getInt64(block_states[target]),
                                        state_var);
                    builder.CreateBr(loop_end);
                    term->eraseFromParent();
                }
                // If target is not in block_states (e.g., dispatcher, loop_end),
                // leave it as is
            }
            else
            {
                // Conditional branch: select between two states
                BasicBlock *true_bb = br->getSuccessor(0);
                BasicBlock *false_bb = br->getSuccessor(1);
                Value *cond = br->getCondition();

                // Check if both targets are in our flattened blocks
                bool true_in_map = block_states.count(true_bb);
                bool false_in_map = block_states.count(false_bb);

                if (true_in_map && false_in_map)
                {
                    Value *selected = builder.CreateSelect(
                        cond, builder.getInt64(block_states[true_bb]),
                        builder.getInt64(block_states[false_bb]));
                    builder.CreateStore(selected, state_var);
                    builder.CreateBr(loop_end);
                    term->eraseFromParent();
                }
                else if (true_in_map || false_in_map)
                {
                    // One branch is in the map, one is not (external/return block)
                    // Create a conditional jump to either loop_end or the external
                    // target
                    if (true_in_map)
                    {
                        // true branch is flattened, false branch is external
                        BasicBlock *state_update_block =
                            BasicBlock::Create(ctx, "cff.state_update", &f);
                        builder.SetInsertPoint(state_update_block);
                        builder.CreateStore(builder.getInt64(block_states[true_bb]),
                                            state_var);
                        builder.CreateBr(loop_end);

                        builder.SetInsertPoint(term);
                        BranchInst *new_br =
                            builder.CreateCondBr(cond, state_update_block, false_bb);
                        term->eraseFromParent();
                    }
                    else
                    {
                        // false branch is flattened, true branch is external
                        BasicBlock *state_update_block =
                            BasicBlock::Create(ctx, "cff.state_update", &f);
                        builder.SetInsertPoint(state_update_block);
                        builder.CreateStore(builder.getInt64(block_states[false_bb]),
                                            state_var);
                        builder.CreateBr(loop_end);

                        builder.SetInsertPoint(term);
                        BranchInst *new_br =
                            builder.CreateCondBr(cond, true_bb, state_update_block);
                        term->eraseFromParent();
                    }
                }
                // If neither target is in the map, leave the terminator as is
            }
        }
        // Return instructions and other terminators are left unchanged
    }

    // Ensure all allocas are in entry block for proper stack frame layout
    FunctionUtils::EnsureAllocasInEntryBlocks(f);
}
