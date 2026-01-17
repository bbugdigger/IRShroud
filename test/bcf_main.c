#include <stdio.h>
#include <stdlib.h>

// Test Bogus Control Flow (BCF) obfuscation
// BCF adds fake control flow paths with opaque predicates that are never executed

// Test with default settings (random pattern, 30% chance)
__attribute__((annotate("bcf")))
int simple_add(int a, int b) {
    int result = a + b;
    result *= 2;
    return result;
}

// Test with IfElse pattern (pattern=0)
__attribute__((annotate("bcf:1,0,50,1,1,1")))  // 1 iter, IfElse, 50% chance, depth=1, branches=1, junk=1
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

// Test with IfElseIf pattern (pattern=1)
__attribute__((annotate("bcf:1,1,60,2,4,1")))  // 1 iter, IfElseIf, 60% chance, depth=2, 4 branches, junk
int sum_to_n(int n) {
    int sum = 0;
    for (int i = 1; i <= n; i++) {
        sum += i;
    }
    return sum;
}

// Test with WhileLoop pattern (pattern=2)
__attribute__((annotate("bcf:1,2,70,1,1,1")))  // 1 iter, WhileLoop, 70% chance
int factorial(int n) {
    if (n <= 1) return 1;
    int result = 1;
    for (int i = 2; i <= n; i++) {
        result *= i;
    }
    return result;
}

// Test with DoWhile pattern (pattern=3)
__attribute__((annotate("bcf:1,3,80,1,1,1")))  // 1 iter, DoWhile, 80% chance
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

// Test with NestedWhile pattern (pattern=4) with depth=3
__attribute__((annotate("bcf:1,4,90,3,1,1")))  // 1 iter, NestedWhile, 90% chance, depth=3
int gcd(int a, int b) {
    while (b != 0) {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

// Test with Random pattern (pattern=5) and multiple iterations
__attribute__((annotate("bcf:3,5,40,2,3,1")))  // 3 iterations, Random pattern, 40% chance
int complex_calc(int x, int y, int z) {
    int a = x * y + z;
    int b = (a << 2) ^ y;
    int c = b - (z * x);
    int d = (a + b + c) / 2;
    return d % 100;
}

// Test without junk code insertion
__attribute__((annotate("bcf:2,0,100,1,1,0")))  // 2 iter, IfElse, 100% chance, no junk
int no_junk_function(int x) {
    int result = x * 2;
    result += 5;
    result /= 3;
    return result;
}

// Test heavy obfuscation
__attribute__((annotate("bcf:3,4,80,3,3,1")))  // Heavy: 3 iterations, nested while, 80% chance, depth 3
int heavy_obfuscation(int n) {
    int result = 0;
    for (int i = 0; i < n; i++) {
        result += i * i;
        if (result > 1000) {
            result /= 2;
        }
    }
    return result;
}

int main(int argc, char *argv[]) {
    printf("=== Bogus Control Flow Test ===\n\n");

    // Test simple_add
    int val = simple_add(5, 3);
    printf("simple_add(5, 3) = %d (expected: 16)\n", val);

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
    printf("\nFibonacci sequence:\n");
    for (int i = 0; i <= 10; i++) {
        printf("  fib(%d) = %d\n", i, fibonacci(i));
    }

    // Test gcd
    printf("\ngcd tests:\n");
    printf("  gcd(48, 18) = %d (expected: 6)\n", gcd(48, 18));
    printf("  gcd(100, 25) = %d (expected: 25)\n", gcd(100, 25));
    printf("  gcd(17, 13) = %d (expected: 1)\n", gcd(17, 13));

    // Test complex_calc
    printf("\ncomplex_calc(10, 20, 30) = %d\n", complex_calc(10, 20, 30));

    // Test no_junk_function
    printf("\nno_junk_function(15) = %d (expected: 11)\n", no_junk_function(15));

    // Test heavy_obfuscation
    printf("\nheavy_obfuscation(10) = %d\n", heavy_obfuscation(10));

    printf("\n=== All tests completed ===\n");
    
    // Verify correctness
    int errors = 0;
    if (simple_add(5, 3) != 16) errors++;
    if (classify(-5) != -1) errors++;
    if (classify(0) != 0) errors++;
    if (classify(7) != 1) errors++;
    if (sum_to_n(10) != 55) errors++;
    if (factorial(5) != 120) errors++;
    if (fibonacci(10) != 55) errors++;
    if (gcd(48, 18) != 6) errors++;
    if (no_junk_function(15) != 11) errors++;

    if (errors > 0) {
        printf("\nERROR: %d test(s) failed!\n", errors);
        return 1;
    }

    printf("\nSUCCESS: All correctness checks passed!\n");
    return 0;
}
