#pragma once

#include <core/IRShroudPassOptions.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>
#include <map>

using namespace llvm;

/// Context for opaque constant generation within a function.
/// Contains two stack-allocated variables that are initialized with
/// cross-referenced pointer values, providing entropy for opaque expressions.
struct OpaqueConstantContext
{
    AllocaInst *T1 = nullptr; // First opaque variable
    AllocaInst *T2 = nullptr; // Second opaque variable
};

/// OpaqueConstants obfuscation pass
///
/// This pass hides constant integers by replacing them with mathematically
/// equivalent but complex expressions that compute the same value at runtime.
///
/// The technique:
/// 1. Creates two stack variables (T1, T2) initialized with each other's
/// addresses
/// 2. For zero constants: Uses XOR-based expressions like (X^Y) - (Y^X) = 0
/// 3. For one constants: Uses OR/AND expressions that produce 1
/// 4. For other constants: Splits into LHS + RHS and reconstructs with opaque
/// zero
///
/// This makes static analysis unable to determine the actual constant values
/// without executing the code or performing complex symbolic analysis.
class OpaqueConstants
{
  public:
    static void RunOnFunction(Function &f, IRShroudPassOptions *options);

    static void RegisterFromAnnotation(Function &f,
                                       IRShroudAnnotationArgs *args);

    inline static IRShroudFunctionPass pass_info = {
        .RunOnFunction = RunOnFunction,
        .RegisterFromAnnotation = RegisterFromAnnotation,
        .Name = "OpaqueConstants",
        .CodeName = "oc",
    };

  private:
    /// Main obfuscation entry point
    static bool ObfuscateFunction(Function &f, int chance, uint64_t min_value);

    /// Get or create the opaque context for a function
    static OpaqueConstantContext *GetOrCreateContext(Function &f);

    /// Process a single instruction, replacing constant operands
    static bool ProcessInstruction(Instruction &I, OpaqueConstantContext &ctx,
                                   int chance, uint64_t min_value);

    /// Generate an opaque zero value
    static Value *GenerateOpaqueZero(Instruction &I, OpaqueConstantContext &ctx,
                                     Type *ty);

    /// Generate an opaque one value
    static Value *GenerateOpaqueOne(Instruction &I, OpaqueConstantContext &ctx,
                                    Type *ty);

    /// Generate an opaque constant value (for values > 1)
    static Value *GenerateOpaqueConstant(Instruction &I,
                                         OpaqueConstantContext &ctx,
                                         ConstantInt *ci);

    /// Per-function context storage
    static std::map<Function *, OpaqueConstantContext> Contexts;
};
