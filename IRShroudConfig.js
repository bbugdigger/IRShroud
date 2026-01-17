// IRShroud Configuration File
// This file controls which obfuscation passes are applied to which functions
//
// Passes can be registered in two ways:
// 1. Via this JS config file (RunOnFunction callback)
// 2. Via __attribute__((annotate("pass:args"))) in C/C++ source
//
// Currently, only __attribute__ annotations are active.
// Uncomment the z.RegisterPass calls below to enable global passes.

class IRShroudPlugin {
    Init() {
        z.log("IRShroud initialized");
    }

    RunOnFunction(name) {
        // Uncomment to apply passes globally to all functions:
        //
        // z.RegisterPass(ObfuscationType.MixedBooleanArithmetic, {
        //     PassIterations: 2,
        // });
        //
        // z.RegisterPass(ObfuscationType.JunkCodeInsertion, {
        //     PassIterations: 1,
        //     Density: 30,
        //     MaxJunkOps: 5,
        // });

        // Example: Apply to specific function only
        // if (name === "my_secret_function") {
        //     z.RegisterPass(ObfuscationType.ControlFlowFlattening, {
        //         PassIterations: 1,
        //     });
        // }
    }
}

z.RegisterClass(new IRShroudPlugin());
