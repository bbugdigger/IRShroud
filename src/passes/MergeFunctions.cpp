#include <passes/MergeFunctions.h>
#include <core/IRShroudMetaData.h>
#include <utils/FunctionUtils.h>
#include <utils/Logger.h>
#include <utils/Random.h>

#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/ValueMapper.h>

#include <map>
#include <set>

using namespace llvm;

// ============================================================================
// Helper functions
// ============================================================================

/// Get the maximum number of parameters among all functions in a group
static unsigned GetMaxParams(std::vector<MergeFunctions::FunctionInfo> &group)
{
    unsigned max_params = 0;
    for (auto &info : group)
    {
        unsigned arg_count = static_cast<unsigned>(info.Func->arg_size());
        if (arg_count > max_params)
            max_params = arg_count;
    }
    return max_params;
}

/// Check if all functions in a group return void
static bool AllReturnVoid(std::vector<MergeFunctions::FunctionInfo> &group)
{
    for (auto &info : group)
    {
        if (!info.Func->getReturnType()->isVoidTy())
            return false;
    }
    return true;
}

/// Get the common return type (or i64 for mixed types)
static Type *GetUnifiedReturnType(LLVMContext &ctx,
                                  std::vector<MergeFunctions::FunctionInfo> &group)
{
    if (AllReturnVoid(group))
        return Type::getVoidTy(ctx);

    // Use i64 as the unified return type for mixed return types
    // Values will be cast as needed
    return Type::getInt64Ty(ctx);
}

// ============================================================================
// MergeFunctions implementation
// ============================================================================

bool MergeFunctions::CanMerge(Function &f)
{
    // Skip declarations
    if (f.isDeclaration())
        return false;

    // Skip intrinsics
    if (f.isIntrinsic())
        return false;

    // Skip functions with exceptions
    if (FunctionUtils::HasCXXExceptions(f))
        return false;

    // Skip vararg functions
    if (f.isVarArg())
        return false;

    // Skip functions with special attributes
    if (f.hasFnAttribute(Attribute::Naked) ||
        f.hasFnAttribute(Attribute::NoInline) ||
        f.hasFnAttribute(Attribute::AlwaysInline))
        return false;

    // Skip internal/outlined functions
    StringRef name = f.getName();
    if (name.starts_with("__irshroud") || name.starts_with("llvm.") ||
        name.starts_with("__cxa_") || name.starts_with("__gxx_"))
        return false;

    return true;
}

int MergeFunctions::GetGroupId(Function &f)
{
    // Check for irshroud metadata with mf pass
    MDNode *root = f.getMetadata("irshroud");
    if (!root)
        return -1;

    for (const auto &op : root->operands())
    {
        if (auto *node = dyn_cast<MDNode>(op.get()))
        {
            if (auto *name_md = dyn_cast<MDString>(node->getOperand(0)))
            {
                if (name_md->getString() == "mf")
                {
                    // Get the group ID from parameters
                    if (node->getNumOperands() >= 2)
                    {
                        if (auto *params = dyn_cast<MDNode>(node->getOperand(1)))
                        {
                            // Look for "MergeFunctions.GroupId" or just use first
                            // value
                            for (unsigned i = 0; i + 1 < params->getNumOperands();
                                 i += 2)
                            {
                                if (auto *key =
                                        dyn_cast<MDString>(params->getOperand(i)))
                                {
                                    if (key->getString() ==
                                        "MergeFunctions.GroupId")
                                    {
                                        if (auto *val = dyn_cast<ConstantAsMetadata>(
                                                params->getOperand(i + 1)))
                                        {
                                            if (auto *ci = dyn_cast<ConstantInt>(
                                                    val->getValue()))
                                            {
                                                return ci->getZExtValue();
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    // Default group 0 if no group ID specified
                    return 0;
                }
            }
        }
    }
    return -1;
}

FunctionType *
MergeFunctions::CreateUnifiedType(LLVMContext &ctx,
                                  std::vector<FunctionInfo> &group)
{
    // First parameter is the function selector (i32)
    SmallVector<Type *, 8> param_types;
    param_types.push_back(Type::getInt32Ty(ctx));

    // Add unified parameters - use i64 for all to allow casting
    unsigned max_params = GetMaxParams(group);
    for (unsigned i = 0; i < max_params; i++)
    {
        param_types.push_back(Type::getInt64Ty(ctx));
    }

    Type *ret_type = GetUnifiedReturnType(ctx, group);

    return FunctionType::get(ret_type, param_types, false);
}

Function *MergeFunctions::CreateMergedFunction(Module &m,
                                               std::vector<FunctionInfo> &group,
                                               int group_id)
{
    LLVMContext &ctx = m.getContext();

    // Create the unified function type
    FunctionType *merged_type = CreateUnifiedType(ctx, group);

    // Create the merged function
    std::string merged_name =
        "__irshroud_merged_" + std::to_string(group_id) + "_" +
        std::to_string(Random::UInt32() & 0xFFFF);

    Function *merged_fn =
        Function::Create(merged_type, GlobalValue::InternalLinkage, merged_name, m);

    // Mark as obfuscated to prevent re-processing
    IRShroudPassesMetadata::MarkObfuscated(*merged_fn);

    // Create entry block with switch
    BasicBlock *entry_bb = BasicBlock::Create(ctx, "entry", merged_fn);
    BasicBlock *default_bb = BasicBlock::Create(ctx, "default", merged_fn);

    IRBuilder<> builder(ctx);

    // Get the function selector argument
    auto arg_it = merged_fn->arg_begin();
    Value *selector = &*arg_it;
    selector->setName("func_id");

    // Collect unified arguments
    std::vector<Value *> unified_args;
    ++arg_it;
    for (unsigned i = 0; arg_it != merged_fn->arg_end(); ++arg_it, ++i)
    {
        arg_it->setName("arg" + std::to_string(i));
        unified_args.push_back(&*arg_it);
    }

    // Create the switch instruction
    builder.SetInsertPoint(entry_bb);
    SwitchInst *switch_inst =
        builder.CreateSwitch(selector, default_bb, group.size());

    // Default case returns 0 or void
    builder.SetInsertPoint(default_bb);
    if (merged_type->getReturnType()->isVoidTy())
    {
        builder.CreateRetVoid();
    }
    else
    {
        builder.CreateRet(ConstantInt::get(merged_type->getReturnType(), 0));
    }

    // Create a case for each function
    for (auto &info : group)
    {
        Function *orig_fn = info.Func;
        int func_id = info.FuncId;

        // Create case basic block
        BasicBlock *case_bb = BasicBlock::Create(
            ctx, "case_" + orig_fn->getName().str(), merged_fn);

        // Add case to switch
        switch_inst->addCase(ConstantInt::get(Type::getInt32Ty(ctx), func_id),
                             case_bb);

        builder.SetInsertPoint(case_bb);

        // Prepare arguments for the original function
        SmallVector<Value *, 8> call_args;
        unsigned param_idx = 0;
        for (Argument &arg : orig_fn->args())
        {
            if (param_idx < unified_args.size())
            {
                Value *unified_arg = unified_args[param_idx];

                // Cast from i64 to the expected type
                Type *expected_type = arg.getType();
                Value *casted_arg;

                if (expected_type->isPointerTy())
                {
                    casted_arg =
                        builder.CreateIntToPtr(unified_arg, expected_type);
                }
                else if (expected_type->isIntegerTy())
                {
                    casted_arg =
                        builder.CreateTrunc(unified_arg, expected_type);
                }
                else if (expected_type->isFloatingPointTy())
                {
                    // For floats, bitcast from int
                    Type *int_type =
                        Type::getIntNTy(ctx, expected_type->getPrimitiveSizeInBits());
                    Value *trunced = builder.CreateTrunc(unified_arg, int_type);
                    casted_arg = builder.CreateBitCast(trunced, expected_type);
                }
                else
                {
                    // Fallback: just use the unified arg
                    casted_arg = unified_arg;
                }

                call_args.push_back(casted_arg);
            }
            ++param_idx;
        }

        // Call the original function
        Value *result = builder.CreateCall(orig_fn, call_args);

        // Return the result
        if (merged_type->getReturnType()->isVoidTy())
        {
            builder.CreateRetVoid();
        }
        else
        {
            Value *ret_val;
            Type *orig_ret_type = orig_fn->getReturnType();

            if (orig_ret_type->isVoidTy())
            {
                ret_val = ConstantInt::get(merged_type->getReturnType(), 0);
            }
            else if (orig_ret_type->isPointerTy())
            {
                ret_val =
                    builder.CreatePtrToInt(result, merged_type->getReturnType());
            }
            else if (orig_ret_type->isIntegerTy())
            {
                ret_val =
                    builder.CreateZExt(result, merged_type->getReturnType());
            }
            else if (orig_ret_type->isFloatingPointTy())
            {
                Type *int_type =
                    Type::getIntNTy(ctx, orig_ret_type->getPrimitiveSizeInBits());
                Value *as_int = builder.CreateBitCast(result, int_type);
                ret_val = builder.CreateZExt(as_int, merged_type->getReturnType());
            }
            else
            {
                ret_val = ConstantInt::get(merged_type->getReturnType(), 0);
            }

            builder.CreateRet(ret_val);
        }

        Logger::Info("[MergeFunctions] Added {} to merged function (id={})",
                     demangle(orig_fn->getName()), func_id);
    }

    return merged_fn;
}

void MergeFunctions::RewriteCallSites(Module &m, Function *merged_fn,
                                      std::vector<FunctionInfo> &group)
{
    LLVMContext &ctx = m.getContext();
    FunctionType *merged_type = merged_fn->getFunctionType();

    for (auto &info : group)
    {
        Function *orig_fn = info.Func;
        int func_id = info.FuncId;

        // Collect all call sites to this function
        SmallVector<CallInst *, 16> call_sites;
        for (User *u : orig_fn->users())
        {
            if (auto *ci = dyn_cast<CallInst>(u))
            {
                // Only rewrite if this is a direct call (not a function pointer
                // use)
                if (ci->getCalledFunction() == orig_fn)
                {
                    call_sites.push_back(ci);
                }
            }
        }

        // Rewrite each call site
        for (CallInst *ci : call_sites)
        {
            IRBuilder<> builder(ci);

            // Build argument list for merged function
            SmallVector<Value *, 8> new_args;

            // First arg: function selector
            new_args.push_back(ConstantInt::get(Type::getInt32Ty(ctx), func_id));

            // Convert original args to i64
            unsigned param_idx = 0;
            unsigned max_params = merged_type->getNumParams() - 1; // Exclude selector

            for (unsigned i = 0; i < ci->arg_size() && param_idx < max_params;
                 ++i, ++param_idx)
            {
                Value *orig_arg = ci->getArgOperand(i);
                Type *orig_type = orig_arg->getType();
                Value *converted;

                if (orig_type->isPointerTy())
                {
                    converted =
                        builder.CreatePtrToInt(orig_arg, Type::getInt64Ty(ctx));
                }
                else if (orig_type->isIntegerTy())
                {
                    converted =
                        builder.CreateZExt(orig_arg, Type::getInt64Ty(ctx));
                }
                else if (orig_type->isFloatingPointTy())
                {
                    Type *int_type =
                        Type::getIntNTy(ctx, orig_type->getPrimitiveSizeInBits());
                    Value *as_int = builder.CreateBitCast(orig_arg, int_type);
                    converted = builder.CreateZExt(as_int, Type::getInt64Ty(ctx));
                }
                else
                {
                    converted = ConstantInt::get(Type::getInt64Ty(ctx), 0);
                }

                new_args.push_back(converted);
            }

            // Fill remaining args with zeros
            while (param_idx < max_params)
            {
                new_args.push_back(ConstantInt::get(Type::getInt64Ty(ctx), 0));
                ++param_idx;
            }

            // Create the call to merged function
            Value *new_call = builder.CreateCall(merged_fn, new_args);

            // Convert result back to original type if needed
            if (!ci->getType()->isVoidTy())
            {
                Value *converted_result;
                Type *orig_ret_type = ci->getType();

                if (orig_ret_type->isPointerTy())
                {
                    converted_result =
                        builder.CreateIntToPtr(new_call, orig_ret_type);
                }
                else if (orig_ret_type->isIntegerTy())
                {
                    converted_result =
                        builder.CreateTrunc(new_call, orig_ret_type);
                }
                else if (orig_ret_type->isFloatingPointTy())
                {
                    Type *int_type =
                        Type::getIntNTy(ctx, orig_ret_type->getPrimitiveSizeInBits());
                    Value *trunced = builder.CreateTrunc(new_call, int_type);
                    converted_result =
                        builder.CreateBitCast(trunced, orig_ret_type);
                }
                else
                {
                    converted_result = new_call;
                }

                ci->replaceAllUsesWith(converted_result);
            }

            ci->eraseFromParent();
        }

        // Make original function internal (if no remaining users, will be
        // removed by optimizer)
        if (orig_fn->hasExternalLinkage())
        {
            orig_fn->setLinkage(GlobalValue::InternalLinkage);
        }

        Logger::Info("[MergeFunctions] Rewrote {} call sites for {}",
                     call_sites.size(), demangle(orig_fn->getName()));
    }
}

bool MergeFunctions::RunOnModule(Module &m)
{
    // Collect functions by group
    std::map<int, std::vector<FunctionInfo>> groups;

    for (Function &f : m)
    {
        if (!CanMerge(f))
            continue;

        int group_id = GetGroupId(f);
        if (group_id < 0)
            continue;

        FunctionInfo info;
        info.Func = &f;
        info.GroupId = group_id;
        info.FuncId = groups[group_id].size();

        groups[group_id].push_back(info);
    }

    if (groups.empty())
    {
        Logger::Info("[MergeFunctions] No functions to merge");
        return false;
    }

    bool changed = false;

    for (auto &[group_id, group] : groups)
    {
        // Need at least 2 functions to merge
        if (group.size() < 2)
        {
            Logger::Info("[MergeFunctions] Group {} has only {} function, skipping",
                         group_id, group.size());
            continue;
        }

        Logger::Info("[MergeFunctions] Merging {} functions in group {}",
                     group.size(), group_id);

        // Create the merged function
        Function *merged_fn = CreateMergedFunction(m, group, group_id);

        // Rewrite all call sites
        RewriteCallSites(m, merged_fn, group);

        changed = true;
    }

    return changed;
}

void MergeFunctions::RunOnFunction(Function &f, IRShroudPassOptions *options)
{
    // This pass operates at module level
    // The per-function callback is used to mark functions for merging
    // Actual merging happens in RunOnModule

    // This is intentionally a no-op since we register metadata via annotation
    // and process at module level
    (void)f;
    (void)options;
}

void MergeFunctions::RegisterFromAnnotation(Function &f,
                                            IRShroudAnnotationArgs *args)
{
    IRShroudMetaDataKV kv = {
        {"PassIterations", 1}, // Always 1 for merge
        {"MergeFunctions.GroupId", args->NextOrDefault(0)},
    };
    IRShroudPassesMetadata::AddPass(f, pass_info.CodeName, kv);
}
