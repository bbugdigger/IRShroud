#include <stdio.h>
#include <stdlib.h>

// Test MBA (Mixed Boolean Arithmetic) obfuscation
// MBA replaces arithmetic operations with equivalent complex expressions

__attribute__((annotate("mba:2")))
int do_xor(int a, int b) {
    return a ^ b;
}

__attribute__((annotate("mba:2")))
int do_add(int a, int b) {
    return a + b;
}

__attribute__((annotate("mba:2")))
int do_sub(int a, int b) {
    return a - b;
}

__attribute__((annotate("mba:2")))
int do_mul(int a, int b) {
    return a * b;
}

__attribute__((annotate("mba:2")))
int do_or(int a, int b) {
    return a | b;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <a> <b>\n", argv[0]);
        printf("Tests MBA obfuscation on various operations\n");
        return 1;
    }

    int a = atoi(argv[1]);
    int b = atoi(argv[2]);

    printf("Testing MBA obfuscation with a=%d, b=%d\n", a, b);
    printf("XOR: %d ^ %d = %d\n", a, b, do_xor(a, b));
    printf("ADD: %d + %d = %d\n", a, b, do_add(a, b));
    printf("SUB: %d - %d = %d\n", a, b, do_sub(a, b));
    printf("MUL: %d * %d = %d\n", a, b, do_mul(a, b));
    printf("OR:  %d | %d = %d\n", a, b, do_or(a, b));

    return 0;
}
