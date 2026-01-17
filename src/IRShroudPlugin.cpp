#include <IRShroudPlugin.h>
#include <atomic>
#include <core/IRShroudCore.h>
#include <llvm/IR/DebugInfo.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/PassManager.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Passes/PassPlugin.h>
#include <passes/StringEncryption.h>
#include <passes/MergeFunctions.h>
#include <quickjs/QuickConfig.h>
#include <quickjs/QuickRt.h>
#include <utils/Logger.h>
#include <utils/ModuleUtils.h>

using namespace llvm;

std::atomic state{false};

PreservedAnalyses IRShroudPlugin::run(Module &m, ModuleAnalysisManager &)
{
    QuickRt::InitRuntime();

    m.getContext().setDiscardValueNames(false);

    StripDebugInfo(m);

    // Run string encryption early so decryption code gets obfuscated by later passes
    StringEncryption::RunOnModule(m);

    ModuleUtils::ExpandCustomAnnotations(m);
    QuickConfig::RegisterPasses(m);

    auto &func_list = m.getFunctionList();
    auto it = func_list.begin();
    while (it != func_list.end())
    {
        IRShroud::RunOnFunction(*it);
        ++it;
    }

    // Run MergeFunctions at module level after all per-function passes
    // This allows functions to be properly annotated before merging
    MergeFunctions::RunOnModule(m);

    ModuleUtils::Finalize(m);

    QuickRt::DestroyInstance();

    Logger::Info("IRShroud: finish.");

    return PreservedAnalyses::none();
}

PassPluginLibraryInfo GetIRShroudPluginPluginInfo()
{
    return {LLVM_PLUGIN_API_VERSION, "IRShroudPlugin", LLVM_VERSION_STRING,
            [](PassBuilder &pb)
            {
                // lto pass
                pb.registerFullLinkTimeOptimizationEarlyEPCallback(
                    [&](ModulePassManager &mpm, OptimizationLevel)
                    {
                        if (state.load())
                            return true;

                        state.store(true);

                        mpm.addPass(IRShroudPlugin());

                        return true;
                    });
            }};
}

extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo()
{
    return GetIRShroudPluginPluginInfo();
}
