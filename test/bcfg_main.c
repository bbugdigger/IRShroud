#include <stdio.h>
#include <stdlib.h>

// Test Break Control Flow (BCFG) obfuscation
// BCFG creates a trampoline function and hides the real implementation
// behind an indirect call with confusing prologue bytes

// Simple function with BCFG
__attribute__((annotate("bcfg")))
int simple_add(int a, int b) {
    return a + b;
}

// Function with control flow - BCFG will clone and redirect
__attribute__((annotate("bcfg")))
int classify(int x) {
    if (x < 0) {
        return -1;
    } else if (x == 0) {
        return 0;
    } else if (x < 10) {
        return 1;
    } else if (x < 100) {
        return 2;
    } else {
        return 3;
    }
}

// Loop-based function
__attribute__((annotate("bcfg")))
int sum_to_n(int n) {
    int sum = 0;
    for (int i = 1; i <= n; i++) {
        sum += i;
    }
    return sum;
}

// Recursive-style (iterative) factorial
__attribute__((annotate("bcfg")))
int factorial(int n) {
    if (n <= 1) return 1;
    int result = 1;
    for (int i = 2; i <= n; i++) {
        result *= i;
    }
    return result;
}

// Fibonacci sequence
__attribute__((annotate("bcfg")))
int fibonacci(int n) {
    if (n <= 0) return 0;
    if (n == 1) return 1;

    int a = 0, b = 1;
    for (int i = 2; i <= n; i++) {
        int temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

// GCD with while loop
__attribute__((annotate("bcfg")))
int gcd(int a, int b) {
    while (b != 0) {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

// Function with multiple parameters
__attribute__((annotate("bcfg")))
int compute(int a, int b, int c, int d) {
    int result = (a * b) + (c - d);
    if (result < 0) {
        result = -result;
    }
    return result % 1000;
}

// Void function test
__attribute__((annotate("bcfg")))
void print_value(int x) {
    printf("Value from BCFG-protected function: %d\n", x);
}

// Function returning pointer-sized value
__attribute__((annotate("bcfg")))
long long big_compute(long long a, long long b) {
    return (a * a) + (b * b);
}

// String processing function
__attribute__((annotate("bcfg")))
int string_length(const char *str) {
    int len = 0;
    while (str[len] != '\0') {
        len++;
    }
    return len;
}

int main(int argc, char *argv[]) {
    printf("=== Break Control Flow (BCFG) Test ===\n\n");

    // Test simple_add
    int val = simple_add(5, 3);
    printf("simple_add(5, 3) = %d (expected: 8)\n", val);

    // Test classify
    printf("\nclassify tests:\n");
    printf("  classify(-5)  = %d (expected: -1)\n", classify(-5));
    printf("  classify(0)   = %d (expected: 0)\n", classify(0));
    printf("  classify(7)   = %d (expected: 1)\n", classify(7));
    printf("  classify(50)  = %d (expected: 2)\n", classify(50));
    printf("  classify(500) = %d (expected: 3)\n", classify(500));

    // Test sum_to_n
    printf("\nsum_to_n(10) = %d (expected: 55)\n", sum_to_n(10));

    // Test factorial
    printf("\nfactorial tests:\n");
    printf("  factorial(0) = %d (expected: 1)\n", factorial(0));
    printf("  factorial(5) = %d (expected: 120)\n", factorial(5));
    printf("  factorial(10) = %d (expected: 3628800)\n", factorial(10));

    // Test fibonacci
    printf("\nFibonacci sequence (first 11):\n");
    for (int i = 0; i <= 10; i++) {
        printf("  fib(%d) = %d\n", i, fibonacci(i));
    }

    // Test gcd
    printf("\ngcd tests:\n");
    printf("  gcd(48, 18) = %d (expected: 6)\n", gcd(48, 18));
    printf("  gcd(100, 25) = %d (expected: 25)\n", gcd(100, 25));
    printf("  gcd(17, 13) = %d (expected: 1)\n", gcd(17, 13));

    // Test compute with multiple parameters
    printf("\ncompute(10, 20, 30, 5) = %d (expected: 225)\n", compute(10, 20, 30, 5));

    // Test void function
    printf("\nVoid function test:\n");
    print_value(42);

    // Test big_compute
    printf("\nbig_compute(100, 200) = %lld (expected: 50000)\n", big_compute(100, 200));

    // Test string_length
    printf("\nstring_length(\"hello\") = %d (expected: 5)\n", string_length("hello"));
    printf("string_length(\"BCFG test!\") = %d (expected: 10)\n", string_length("BCFG test!"));

    printf("\n=== All tests completed ===\n");

    // Verify correctness
    int errors = 0;
    if (simple_add(5, 3) != 8) errors++;
    if (classify(-5) != -1) errors++;
    if (classify(0) != 0) errors++;
    if (classify(7) != 1) errors++;
    if (classify(50) != 2) errors++;
    if (classify(500) != 3) errors++;
    if (sum_to_n(10) != 55) errors++;
    if (factorial(0) != 1) errors++;
    if (factorial(5) != 120) errors++;
    if (factorial(10) != 3628800) errors++;
    if (fibonacci(10) != 55) errors++;
    if (gcd(48, 18) != 6) errors++;
    if (gcd(100, 25) != 25) errors++;
    if (compute(10, 20, 30, 5) != 225) errors++;
    if (big_compute(100, 200) != 50000) errors++;
    if (string_length("hello") != 5) errors++;

    if (errors > 0) {
        printf("\nERROR: %d test(s) failed!\n", errors);
        return 1;
    }

    printf("\nSUCCESS: All correctness checks passed!\n");
    return 0;
}
