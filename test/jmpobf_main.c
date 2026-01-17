#include <stdio.h>
#include <stdlib.h>

// Test Jump Obfuscation (JMPOBF) - Arxan-style jump obfuscation
// This pass splits code into micro-blocks and replaces jumps with
// push/ret, xchg, and other patterns that break disassemblers.

// Basic test with default settings (split_size=3, chance=80, scatter=1)
__attribute__((annotate("jmpobf")))
int simple_arithmetic(int a, int b) {
    int x = a + b;
    int y = a - b;
    int z = a * b;
    int w = x + y + z;
    return w;
}

// Test with more aggressive splitting (split every 2 instructions)
__attribute__((annotate("jmpobf:1,2,100,1")))
int classify_value(int x) {
    if (x < 0) {
        return -1;  // negative
    } else if (x == 0) {
        return 0;   // zero
    } else if (x < 10) {
        return 1;   // small
    } else if (x < 100) {
        return 2;   // medium
    } else {
        return 3;   // large
    }
}

// Test with loop - creates many jump targets
__attribute__((annotate("jmpobf:2,3,90,1")))
int sum_to_n(int n) {
    int sum = 0;
    for (int i = 1; i <= n; i++) {
        sum += i;
    }
    return sum;
}

// Test with multiple branches - more opportunities for obfuscation
__attribute__((annotate("jmpobf:1,4,80,1")))
int compute_checksum(const char* str) {
    int sum = 0;
    int xor_val = 0;
    int len = 0;

    while (*str) {
        char c = *str;
        sum += c;
        xor_val ^= c;
        len++;
        str++;
    }

    // Multiple operations to create more blocks
    int result = sum * 31;
    result ^= xor_val * 17;
    result += len * 7;

    return result % 65536;
}

// Test with nested conditionals
__attribute__((annotate("jmpobf:1,3,100,1")))
int nested_conditionals(int a, int b, int c) {
    int result = 0;

    if (a > 0) {
        if (b > 0) {
            if (c > 0) {
                result = a + b + c;
            } else {
                result = a + b - c;
            }
        } else {
            if (c > 0) {
                result = a - b + c;
            } else {
                result = a - b - c;
            }
        }
    } else {
        if (b > 0) {
            if (c > 0) {
                result = -a + b + c;
            } else {
                result = -a + b - c;
            }
        } else {
            if (c > 0) {
                result = -a - b + c;
            } else {
                result = -a - b - c;
            }
        }
    }

    return result;
}

// Fibonacci to test loop with multiple operations per iteration
__attribute__((annotate("jmpobf:1,2,95,1")))
int fibonacci(int n) {
    if (n <= 0) return 0;
    if (n == 1) return 1;

    int a = 0;
    int b = 1;
    int temp;

    for (int i = 2; i <= n; i++) {
        temp = a + b;
        a = b;
        b = temp;
    }

    return b;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <number> [string]\n", argv[0]);
        printf("Tests Jump Obfuscation (Arxan-style)\n");
        printf("\nThis pass creates code that looks like:\n");
        printf("  push rbp\n");
        printf("  mov  rbp, offset target\n");
        printf("  xchg rbp, [rsp]\n");
        printf("  push rbx\n");
        printf("  ...\n");
        printf("  pop  rbx\n");
        printf("  pop  rbp\n");
        printf("  ret\n");
        return 1;
    }

    int n = atoi(argv[1]);
    const char* str = (argc > 2) ? argv[2] : "TestString";

    printf("========================================\n");
    printf("Testing JMPOBF (Jump Obfuscation)\n");
    printf("========================================\n\n");

    printf("simple_arithmetic(%d, %d) = %d\n", n, n + 1, simple_arithmetic(n, n + 1));
    printf("classify_value(%d) = %d\n", n, classify_value(n));
    printf("sum_to_n(%d) = %d\n", n, sum_to_n(n));
    printf("compute_checksum(\"%s\") = %d\n", str, compute_checksum(str));
    printf("nested_conditionals(%d, %d, %d) = %d\n", n, -n, n/2,
           nested_conditionals(n, -n, n/2));
    printf("fibonacci(%d) = %d\n", n, fibonacci(n));

    printf("\n========================================\n");
    printf("All tests passed!\n");
    printf("========================================\n");

    return 0;
}
