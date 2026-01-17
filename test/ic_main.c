#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Test Indirect Call (IC) obfuscation
// IC transforms direct function calls into indirect calls through computed
// addresses. The address is reconstructed at runtime from two "shares":
//   Address = Share2 - Share1
// This hides the call graph from static analysis tools.

// Helper functions that will be called (targets for indirect call obfuscation)

int add(int a, int b) { return a + b; }

int subtract(int a, int b) { return a - b; }

int multiply(int a, int b) { return a * b; }

int divide(int a, int b) { return b != 0 ? a / b : 0; }

int modulo(int a, int b) { return b != 0 ? a % b : 0; }

int square(int x) { return x * x; }

int cube(int x) { return x * x * x; }

int absolute(int x) { return x < 0 ? -x : x; }

int max(int a, int b) { return a > b ? a : b; }

int min(int a, int b) { return a < b ? a : b; }

int factorial_helper(int n)
{
    if (n <= 1)
        return 1;
    int result = 1;
    for (int i = 2; i <= n; i++)
    {
        result *= i;
    }
    return result;
}

int fibonacci_helper(int n)
{
    if (n <= 0)
        return 0;
    if (n == 1)
        return 1;
    int a = 0, b = 1;
    for (int i = 2; i <= n; i++)
    {
        int temp = a + b;
        a = b;
        b = temp;
    }
    return b;
}

int gcd_helper(int a, int b)
{
    while (b != 0)
    {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

// String helper
int string_hash(const char *str)
{
    int hash = 0;
    while (*str)
    {
        hash = hash * 31 + *str++;
    }
    return hash;
}

// This function has many direct calls that will be transformed to indirect
// calls
__attribute__((annotate("ic"))) int test_arithmetic(int a, int b)
{
    int result = 0;

    // Multiple calls to helper functions
    result += add(a, b);
    result += subtract(a, b);
    result += multiply(a, b);
    result += divide(a, b);
    result += modulo(a, b);

    return result;
}

// Test with 50% probability of transformation
__attribute__((annotate("ic:1,50"))) int test_math_functions(int x)
{
    int result = 0;

    result += square(x);
    result += cube(x);
    result += absolute(-x);
    result += max(x, x * 2);
    result += min(x, x / 2);

    return result;
}

// Test with algorithms
__attribute__((annotate("ic"))) int test_algorithms(int n)
{
    int result = 0;

    result += factorial_helper(n);
    result += fibonacci_helper(n);
    result += gcd_helper(n * 2, n);

    return result;
}

// Test with string operations
__attribute__((annotate("ic"))) int test_string_ops(const char *str)
{
    return string_hash(str);
}

// Test nested calls - outer function with IC
__attribute__((annotate("ic"))) int outer_function(int x)
{
    int a = add(x, 10);
    int b = multiply(a, 2);
    int c = subtract(b, 5);
    return c;
}

// Complex calculation with many calls
__attribute__((annotate("ic"))) int complex_calculation(int a, int b, int c)
{
    int step1 = add(a, b);
    int step2 = multiply(step1, c);
    int step3 = subtract(step2, a);
    int step4 = divide(step3, 2);
    int step5 = square(step4);
    int step6 = modulo(step5, 100);
    return step6;
}

int main(int argc, char *argv[])
{
    printf("=== Indirect Call (IC) Obfuscation Test ===\n\n");

    // Test arithmetic operations
    printf("test_arithmetic(10, 3):\n");
    int arith = test_arithmetic(10, 3);
    // Expected: add(10,3)=13 + subtract(10,3)=7 + multiply(10,3)=30 +
    // divide(10,3)=3 + modulo(10,3)=1 = 54
    printf("  Result: %d (expected: 54)\n", arith);

    // Test math functions
    printf("\ntest_math_functions(5):\n");
    int math = test_math_functions(5);
    // Expected: square(5)=25 + cube(5)=125 + absolute(-5)=5 + max(5,10)=10 +
    // min(5,2)=2 = 167
    printf("  Result: %d (expected: 167)\n", math);

    // Test algorithms
    printf("\ntest_algorithms(5):\n");
    int algo = test_algorithms(5);
    // Expected: factorial(5)=120 + fibonacci(5)=5 + gcd(10,5)=5 = 130
    printf("  Result: %d (expected: 130)\n", algo);

    // Test string operations
    printf("\ntest_string_ops(\"hello\"):\n");
    int hash = test_string_ops("hello");
    printf("  Hash: %d\n", hash);

    // Test outer function
    printf("\nouter_function(5):\n");
    int outer = outer_function(5);
    // Expected: add(5,10)=15 -> multiply(15,2)=30 -> subtract(30,5)=25
    printf("  Result: %d (expected: 25)\n", outer);

    // Test complex calculation
    printf("\ncomplex_calculation(10, 5, 3):\n");
    int complex = complex_calculation(10, 5, 3);
    // step1 = 10+5=15, step2 = 15*3=45, step3 = 45-10=35, step4 = 35/2=17,
    // step5 = 17*17=289, step6 = 289%100=89
    printf("  Result: %d (expected: 89)\n", complex);

    printf("\n=== All tests completed ===\n");

    // Verify correctness
    int errors = 0;
    if (test_arithmetic(10, 3) != 54)
        errors++;
    if (test_math_functions(5) != 167)
        errors++;
    if (test_algorithms(5) != 130)
        errors++;
    if (outer_function(5) != 25)
        errors++;
    if (complex_calculation(10, 5, 3) != 89)
        errors++;

    // Additional verification
    if (add(100, 200) != 300)
        errors++;
    if (multiply(7, 8) != 56)
        errors++;
    if (factorial_helper(6) != 720)
        errors++;
    if (fibonacci_helper(10) != 55)
        errors++;
    if (gcd_helper(48, 18) != 6)
        errors++;

    if (errors > 0)
    {
        printf("\nERROR: %d test(s) failed!\n", errors);
        return 1;
    }

    printf("\nSUCCESS: All correctness checks passed!\n");
    return 0;
}
