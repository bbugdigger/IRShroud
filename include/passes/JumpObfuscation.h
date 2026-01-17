#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>

using namespace llvm;

/// JumpObfuscation - Arxan-style jump obfuscation pass
///
/// This pass implements instruction-level scattering with obfuscated jumps.
/// Instead of simple `jmp` instructions, it uses patterns like:
///   - push <addr>; ret
///   - push <addr>; xchg rbp, [rsp]; jmp rbp  (preserves return address)
///   - mov rbp, <addr>; xchg rbp, [rsp]; ret
///
/// This breaks IDA's linear sweep disassembly and makes control flow analysis
/// much harder for static analysis tools.
///
/// Configuration options:
///   - PassIterations: Number of times to run the pass (default: 1)
///   - JumpObfuscation.SplitSize: Max instructions per block (default: 3)
///   - JumpObfuscation.ObfuscateChance: Chance to obfuscate a jump (default: 80)
///   - JumpObfuscation.ScatterBlocks: Whether to scatter blocks (default: 1)
///
/// Code name: "jmpobf"
class JumpObfuscation
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f,
                                        IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "JumpObfuscation",
        .CodeName = "jmpobf",
    };

  private:
    /// Split function into very small basic blocks (instruction-level)
    static void SplitIntoMicroBlocks(Function &f, int max_instructions);

    /// Obfuscate unconditional branches with push/ret patterns
    static void ObfuscateBranches(Function &f, int obfuscate_chance);
};
