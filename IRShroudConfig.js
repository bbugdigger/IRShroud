// IRShroud Configuration File
// This file controls which obfuscation passes are applied to which functions

class IRShroudPlugin {
    Init() {
        z.log("IRShroud initialized");
    }

    RunOnFunction(name) {
        // Apply MBA obfuscation to all functions by default
        // You can customize this to target specific functions

        // Example: Apply to all functions
        z.RegisterPass(ObfuscationType.MixedBooleanArithmetic, {
            PassIterations: 2,
        });

        // Example: Apply to specific function only
        // if (name === "do_xor") {
        //     z.RegisterPass(ObfuscationType.MixedBooleanArithmetic, {
        //         PassIterations: 3,
        //     });
        // }
    }
}

z.RegisterClass(new IRShroudPlugin());
