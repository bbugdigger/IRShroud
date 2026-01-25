// noinspection JSUnusedGlobalSymbols

declare enum ObfuscationType {
    MixedBooleanArithmetic,
    SimpleIndirectBranch,
    ControlFlowFlattening,
    JunkCodeInsertion,
    FunctionOutline,
}

declare interface FunctionPassOptions {
    /**
     * @default 0
     * @description number of times a pass will run on a function
     */
    PassIterations?: number;
}

declare interface JunkCodeInsertionOptions extends FunctionPassOptions {
    /**
     * @default 30
     * @description Percentage chance (0-100) to insert junk after each instruction
     */
    Density?: number;
    /**
     * @default 5
     * @description Maximum number of junk operations per insertion site
     */
    MaxJunkOps?: number;
}

declare interface FunctionOutlineOptions extends FunctionPassOptions {
    /**
     * @default 30
     * @description Percentage chance (0-100) to outline each basic block
     */
    Probability?: number;
}

declare class z {

    static RegisterClass(claz: Object): void;

    static log(...args: any[]): void;

    static RegisterPass(PassType: ObfuscationType, PassOptions?: FunctionPassOptions): void;

    static AddMetaData(MetaData: string): void;

}

declare interface IRShroudPlugin {

    RunOnFunction(Name: string): void;

    Init(): void;

}
