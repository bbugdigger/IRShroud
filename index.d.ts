// noinspection JSUnusedGlobalSymbols

declare enum ObfuscationType {
    MixedBooleanArithmetic,
}

declare interface FunctionPassOptions {
    /**
     * @default 0
     * @description number of times a pass will run on a function
     */
    PassIterations?: number;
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
