#include <core/IRShroudCore.h>
#include <core/IRShroudMetaData.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Verifier.h>
#include <utils/Logger.h>

void DebugRun(std::string &function_name, IRShroudPassOptions *pass_options);

void IRShroud::RunOnFunction(Function &f)
{
    if (f.isDeclaration() || !f.hasMetadata("irshroud"))
        return;

    if (IRShroudPassesMetadata::IsObfuscated(f))
        return;

    IRShroudPassesMetadata::MarkObfuscated(f);

    Logger::Info("Running passes on {}", demangle(f.getName()));
    std::string function_name = demangle(f.getName());

    for (IRShroudPassOptions pass_options : IRShroudPassesMetadata::PassesOf(f))
    {
        DebugRun(function_name, &pass_options);
        pass_options.RunPass(f);
        if (verifyFunction(f, &errs()))
        {
            f.print(errs());
            Logger::Error("Function verification failed after running {} on {}",
                          pass_options.GetPass().Name, function_name);
        }
    }
}

void DebugRun(std::string &function_name, IRShroudPassOptions *pass_options)
{
    int iterations_count = pass_options->Get("PassIterations");
    Logger::Info("Running {} on {} {} {}", pass_options->GetPass().Name,
                 function_name, iterations_count,
                 iterations_count > 1 ? "times" : "time");
}
