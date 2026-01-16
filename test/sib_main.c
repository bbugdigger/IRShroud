#include <stdio.h>
#include <stdlib.h>

// Test Simple Indirect Branch (SIBR) obfuscation
// SIBR replaces direct branches with indirect branches through a jump table

__attribute__((annotate("sibr:1,80")))
int classify_number(int x) {
    if (x < 0) {
        return -1;  // negative
    } else if (x == 0) {
        return 0;   // zero
    } else if (x < 10) {
        return 1;   // small positive
    } else if (x < 100) {
        return 2;   // medium positive
    } else {
        return 3;   // large positive
    }
}

__attribute__((annotate("sibr:2,90")))
const char* get_grade(int score) {
    if (score >= 90) {
        return "A";
    } else if (score >= 80) {
        return "B";
    } else if (score >= 70) {
        return "C";
    } else if (score >= 60) {
        return "D";
    } else {
        return "F";
    }
}

__attribute__((annotate("sibr:1,100")))
int fibonacci(int n) {
    if (n <= 0) {
        return 0;
    } else if (n == 1) {
        return 1;
    }

    int a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        int temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s <number>\n", argv[0]);
        printf("Tests Simple Indirect Branch obfuscation\n");
        return 1;
    }

    int n = atoi(argv[1]);

    printf("Testing SIBR obfuscation with n=%d\n", n);
    printf("Classification: %d -> %d\n", n, classify_number(n));
    printf("Grade (as score): %d -> %s\n", n, get_grade(n));
    printf("Fibonacci(%d) = %d\n", n, fibonacci(n));

    return 0;
}
