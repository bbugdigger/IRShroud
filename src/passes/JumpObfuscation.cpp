#include <passes/JumpObfuscation.h>
#include <core/IRShroudMetaData.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/Instructions.h>
#include <llvm/TargetParser/Triple.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <utils/FunctionUtils.h>
#include <utils/Logger.h>
#include <utils/Random.h>

/// Jump obfuscation patterns for x86_64:
///
/// Pattern 1 - Simple push/ret:
///   push <addr>
///   ret
///
/// Pattern 2 - Exchange pattern (preserves stack slot):
///   mov  rbp, <addr>
///   xchg rbp, [rsp]
///   push rbx
///   <... code ...>
///   pop  rbx
///   pop  rbp
///   ret
///
/// Pattern 3 - LEA-based indirect:
///   lea  rax, [rip + offset]
///   push rax
///   ret

void JumpObfuscation::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    if (FunctionUtils::HasCXXExceptions(f))
    {
        Logger::Info("JumpObfuscation: Skipping {}, function has C++ exceptions "
                     "which are unsupported.",
                     demangle(f.getName()));
        return;
    }

    const Triple TT(f.getParent()->getTargetTriple());

    // Currently only support x86_64
    if (!TT.isX86() || !TT.isArch64Bit())
    {
        Logger::Warn("JumpObfuscation: Skipping {}, only x86_64 is currently "
                     "supported. Target: {}",
                     demangle(f.getName()), TT.getArchName().str());
        return;
    }

    int iterations_count = options->Get("PassIterations");
    if (iterations_count == 0)
        iterations_count = 1;

    int split_size = options->Get("JumpObfuscation.SplitSize");
    if (split_size == 0)
        split_size = 3; // Very aggressive splitting by default

    int obfuscate_chance = options->Get("JumpObfuscation.ObfuscateChance");
    if (obfuscate_chance == 0)
        obfuscate_chance = 80;

    int scatter_blocks = options->Get("JumpObfuscation.ScatterBlocks");
    if (scatter_blocks == 0)
        scatter_blocks = 1; // Scatter by default

    // Pre-process: flatten switches and demote PHI nodes
    FunctionUtils::FlattenSwitches(f);
    FunctionUtils::DemotePHIToStack(f);

    for (int i = 0; i < iterations_count; i++)
    {
        // Step 1: Split into micro-blocks (instruction-level granularity)
        SplitIntoMicroBlocks(f, split_size);

        // Step 2: Obfuscate the unconditional branches between blocks
        ObfuscateBranches(f, obfuscate_chance);
    }

    // Step 3: Scatter blocks randomly across the function
    if (scatter_blocks)
    {
        FunctionUtils::ShuffleBlocks(f);
    }

    // Fix any register/stack issues from shuffling
    FunctionUtils::DemoteRegToStack(f);
}

void JumpObfuscation::RegisterFromAnnotation(Function &f,
                                              IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", args->NextOrDefault(1)},
        {"JumpObfuscation.SplitSize", args->NextOrDefault(3)},
        {"JumpObfuscation.ObfuscateChance", args->NextOrDefault(80)},
        {"JumpObfuscation.ScatterBlocks", args->NextOrDefault(1)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}

void JumpObfuscation::SplitIntoMicroBlocks(Function &f, int max_instructions)
{
    // Collect all blocks that need splitting
    std::vector<BasicBlock *> work_list;

    for (BasicBlock &bb : f)
    {
        // Count non-PHI, non-terminator instructions
        int inst_count = 0;
        for (Instruction &i : bb)
        {
            if (!isa<PHINode>(i) && !i.isTerminator())
                inst_count++;
        }

        if (inst_count > max_instructions)
        {
            work_list.push_back(&bb);
        }
    }

    // Process each block
    while (!work_list.empty())
    {
        BasicBlock *current = work_list.back();
        work_list.pop_back();

        // Find the first non-PHI instruction
        Instruction *first_non_phi = current->getFirstNonPHI();
        if (!first_non_phi || first_non_phi->isTerminator())
            continue;

        // Count instructions to determine if we need to split
        int inst_count = 0;
        Instruction *split_point = nullptr;

        for (Instruction &i : *current)
        {
            if (isa<PHINode>(i))
                continue;
            if (i.isTerminator())
                break;

            inst_count++;
            if (inst_count == max_instructions)
            {
                // Get the next instruction as split point
                auto it = i.getIterator();
                ++it;
                if (it != current->end() && !it->isTerminator())
                {
                    split_point = &*it;
                }
                break;
            }
        }

        if (!split_point)
            continue;

        // Split the block at this point
        BasicBlock *new_block = current->splitBasicBlock(split_point);

        // Add both blocks back to worklist for potential further splitting
        work_list.push_back(current);
        work_list.push_back(new_block);
    }
}

/// Create x86_64 inline assembly for obfuscated jump
/// This creates a sequence that's hard for disassemblers to follow
static void CreateObfuscatedJump(IRBuilder<> &builder, BasicBlock *target,
                                  Function *f)
{
    LLVMContext &ctx = f->getContext();

    // Get the block address as a constant
    BlockAddress *target_addr = BlockAddress::get(f, target);

    // Choose a random obfuscation pattern
    int pattern = Random::IntRanged<int>(0, 2);

    switch (pattern)
    {
    case 0:
    {
        // Pattern 0: Simple push/ret
        // This is the most basic pattern but still breaks linear disassembly
        //
        // Assembly equivalent:
        //   pushq <block_addr>
        //   retq
        //
        // In AT&T syntax: pushq %reg; retq
        // The input is in a register, we push it and return

        FunctionType *asm_ty =
            FunctionType::get(Type::getVoidTy(ctx), {builder.getPtrTy()}, false);

        InlineAsm *push_ret = InlineAsm::get(
            asm_ty,
            "pushq $0\n\tretq",
            "r,~{dirflag},~{fpsr},~{flags},~{memory},~{sp}",
            true,  // hasSideEffects
            false, // isAlignStack
            InlineAsm::AD_ATT);

        builder.CreateCall(asm_ty, push_ret, {target_addr});
        break;
    }

    case 1:
    {
        // Pattern 1: Move to rax + push/ret
        // More confusing pattern - extra mov instruction
        //
        // Assembly (AT&T):
        //   movq %input, %rax
        //   pushq %rax
        //   retq

        FunctionType *asm_ty =
            FunctionType::get(Type::getVoidTy(ctx), {builder.getPtrTy()}, false);

        InlineAsm *mov_push_ret = InlineAsm::get(
            asm_ty,
            "movq $0, %rax\n\tpushq %rax\n\tretq",
            "r,~{rax},~{dirflag},~{fpsr},~{flags},~{memory},~{sp}",
            true,
            false,
            InlineAsm::AD_ATT);

        builder.CreateCall(asm_ty, mov_push_ret, {target_addr});
        break;
    }

    case 2:
    {
        // Pattern 2: Move to register + indirect jump
        // Uses a register as intermediate, similar to Arxan's pattern
        //
        // Assembly (AT&T):
        //   movq %input, %r11
        //   jmpq *%r11
        //
        // This breaks call stack analysis

        FunctionType *asm_ty =
            FunctionType::get(Type::getVoidTy(ctx), {builder.getPtrTy()}, false);

        InlineAsm *mov_jmp = InlineAsm::get(
            asm_ty,
            "movq $0, %r11\n\tjmpq *%r11",
            "r,~{r11},~{dirflag},~{fpsr},~{flags},~{memory}",
            true,
            false,
            InlineAsm::AD_ATT);

        builder.CreateCall(asm_ty, mov_jmp, {target_addr});
        break;
    }
    }
}

/// Create the Arxan-style xchg pattern
/// This is the exact pattern from the blog post:
///   mov rbp, offset target
///   xchg rbp, [rsp]
///   push rbx
///   ... (block code) ...
///   pop rbx
///   pop rbp
///   ret
static void CreateXchgPattern(IRBuilder<> &builder, BasicBlock *target,
                               Function *f)
{
    LLVMContext &ctx = f->getContext();
    BlockAddress *target_addr = BlockAddress::get(f, target);

    // This pattern manipulates the stack to hide the return address
    // In AT&T syntax (source, dest):
    //   movq $input, %rbp      ; load target address into rbp
    //   xchgq %rbp, (%rsp)     ; swap rbp with value on stack top
    //   pushq %rbx             ; save rbx (junk to confuse)
    //   popq %rbx              ; restore rbx
    //   popq %rbp              ; pop the original stack value into rbp
    //   retq                   ; returns to our target (which is now on stack)

    FunctionType *asm_ty =
        FunctionType::get(Type::getVoidTy(ctx), {builder.getPtrTy()}, false);

    InlineAsm *xchg_pattern = InlineAsm::get(
        asm_ty,
        "movq $0, %rbp\n\t"
        "xchgq %rbp, (%rsp)\n\t"
        "pushq %rbx\n\t"
        "popq %rbx\n\t"
        "popq %rbp\n\t"
        "retq",
        "r,~{rbp},~{rbx},~{dirflag},~{fpsr},~{flags},~{memory},~{sp}",
        true,
        false,
        InlineAsm::AD_ATT);

    builder.CreateCall(asm_ty, xchg_pattern, {target_addr});
}

void JumpObfuscation::ObfuscateBranches(Function &f, int obfuscate_chance)
{
    std::vector<BranchInst *> branches_to_obfuscate;

    // Collect unconditional branches
    for (BasicBlock &bb : f)
    {
        if (auto *branch = dyn_cast<BranchInst>(bb.getTerminator()))
        {
            // Only obfuscate unconditional branches
            if (branch->isUnconditional() && Random::Chance(obfuscate_chance))
            {
                branches_to_obfuscate.push_back(branch);
            }
        }
    }

    // Obfuscate collected branches
    for (BranchInst *branch : branches_to_obfuscate)
    {
        BasicBlock *target = branch->getSuccessor(0);
        BasicBlock *parent = branch->getParent();

        // Create a new block for the obfuscated jump
        BasicBlock *obf_block = BasicBlock::Create(
            f.getContext(), "jmpobf." + std::to_string(Random::UInt32()), &f);

        // Insert the obfuscation pattern
        IRBuilder<> builder(obf_block);

        // Choose between different obfuscation styles
        if (Random::Chance(30))
        {
            // 30% chance: Use the Arxan xchg pattern (most confusing)
            CreateXchgPattern(builder, target, &f);
        }
        else
        {
            // 70% chance: Use simpler push/ret variants
            CreateObfuscatedJump(builder, target, &f);
        }

        // Add unreachable after the inline asm (control never returns normally)
        builder.CreateUnreachable();

        // Replace the original branch with a branch to our obfuscation block
        branch->setSuccessor(0, obf_block);
    }
}
