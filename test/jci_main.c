#include <stdio.h>
#include <stdlib.h>

// Test junk code insertion
// The obfuscator will insert dead code, opaque predicates, fake loops, etc.

// Simple function to test junk insertion
__attribute__((annotate("jci:2,50,6")))  // 2 iterations, 50% density, max 6 ops
int compute_value(int a, int b) {
    int result = a + b;
    result *= 2;
    result -= a;
    result += b * 3;
    return result;
}

// Function with conditionals - good target for opaque predicates
__attribute__((annotate("jci:1,40,4")))
int classify_number(int n) {
    if (n < 0) {
        return -1;  // negative
    } else if (n == 0) {
        return 0;   // zero
    } else if (n < 10) {
        return 1;   // small positive
    } else if (n < 100) {
        return 2;   // medium positive
    } else {
        return 3;   // large positive
    }
}

// Function with a loop - junk will be inserted in loop body
__attribute__((annotate("jci:1,30,5")))
int sum_array(int *arr, int len) {
    int sum = 0;
    for (int i = 0; i < len; i++) {
        sum += arr[i];
    }
    return sum;
}

// Recursive function
__attribute__((annotate("jci:1,25,3")))
int fibonacci(int n) {
    if (n <= 1) {
        return n;
    }
    return fibonacci(n - 1) + fibonacci(n - 2);
}

// Function with multiple operations per line
__attribute__((annotate("jci:2,60,8")))
int complex_calc(int x, int y, int z) {
    int a = x * y + z;
    int b = (a << 2) ^ y;
    int c = b - (z * x);
    int d = (a + b + c) / 2;
    return d % 100;
}

int main(int argc, char *argv[]) {
    printf("=== Junk Code Insertion Test ===\n\n");

    // Test compute_value
    int val = compute_value(5, 3);
    printf("compute_value(5, 3) = %d\n", val);

    // Test classify_number
    printf("\nclassify_number tests:\n");
    printf("  classify(-5) = %d\n", classify_number(-5));
    printf("  classify(0)  = %d\n", classify_number(0));
    printf("  classify(7)  = %d\n", classify_number(7));
    printf("  classify(50) = %d\n", classify_number(50));
    printf("  classify(500) = %d\n", classify_number(500));

    // Test sum_array
    int arr[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    int sum = sum_array(arr, 10);
    printf("\nsum_array([1..10]) = %d\n", sum);

    // Test fibonacci
    printf("\nFibonacci sequence:\n");
    for (int i = 0; i <= 10; i++) {
        printf("  fib(%d) = %d\n", i, fibonacci(i));
    }

    // Test complex_calc
    int result = complex_calc(10, 20, 30);
    printf("\ncomplex_calc(10, 20, 30) = %d\n", result);

    printf("\n=== All tests completed ===\n");
    return 0;
}
