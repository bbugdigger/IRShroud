#include <stdio.h>
#include <stdlib.h>

// Test Opaque Constants (OC) obfuscation
// OC replaces constant integers with mathematically equivalent expressions
// that compute the same value at runtime but hide the constants from static
// analysis.

// Test with zero constants
__attribute__((annotate("oc"))) int test_zero_constants(int x)
{
    int a = x + 0;           // Zero constant
    int b = a * 1 + 0;       // Zero and one constants
    int c = b - 0;           // Zero constant
    return c;
}

// Test with one constants
__attribute__((annotate("oc"))) int test_one_constants(int x)
{
    int a = x * 1;           // One constant
    int b = a / 1;           // One constant
    int c = b + 1 - 1;       // One constants
    return c;
}

// Test with small constants
__attribute__((annotate("oc"))) int test_small_constants(int x)
{
    int a = x + 5;           // Small constant 5
    int b = a - 3;           // Small constant 3
    int c = b * 2;           // Small constant 2
    return c;
}

// Test with larger constants
__attribute__((annotate("oc"))) int test_large_constants(int x)
{
    int a = x + 100;         // Constant 100
    int b = a - 50;          // Constant 50
    int c = b + 1000;        // Constant 1000
    return c;
}

// Test with constants in comparisons
__attribute__((annotate("oc"))) int test_comparison_constants(int x)
{
    if (x > 10)
    {
        return 100;
    }
    else if (x > 5)
    {
        return 50;
    }
    else if (x > 0)
    {
        return 25;
    }
    return 0;
}

// Test with array indexing constants
__attribute__((annotate("oc"))) int test_array_constants(void)
{
    int arr[5] = {10, 20, 30, 40, 50};
    int sum = 0;
    sum += arr[0];           // Index 0
    sum += arr[1];           // Index 1
    sum += arr[2];           // Index 2
    sum += arr[3];           // Index 3
    sum += arr[4];           // Index 4
    return sum;
}

// Test with bitwise operations
__attribute__((annotate("oc"))) int test_bitwise_constants(int x)
{
    int a = x & 0xFF;        // Mask constant
    int b = a | 0x100;       // Set bit constant
    int c = b ^ 0x55;        // XOR constant
    int d = c << 2;          // Shift constant
    int e = d >> 1;          // Shift constant
    return e;
}

// Test with 50% probability (some constants may not be obfuscated)
__attribute__((annotate("oc:1,50"))) int test_probabilistic(int x)
{
    int a = x + 10;
    int b = a + 20;
    int c = b + 30;
    int d = c + 40;
    return d;
}

// Test with minimum value threshold (only obfuscate constants >= 10)
__attribute__((annotate("oc:1,100,10"))) int test_min_threshold(int x)
{
    int a = x + 5;           // Not obfuscated (< 10)
    int b = a + 15;          // Obfuscated (>= 10)
    int c = b + 3;           // Not obfuscated (< 10)
    int d = c + 100;         // Obfuscated (>= 10)
    return d;
}

// Test return values with constants
__attribute__((annotate("oc"))) int test_return_constants(int x)
{
    if (x == 0)
        return 0;            // Return zero
    if (x == 1)
        return 1;            // Return one
    if (x < 10)
        return 42;           // Return constant
    return 255;              // Return constant
}

// Complex calculation with many constants
__attribute__((annotate("oc"))) int complex_calculation(int a, int b)
{
    int step1 = a + 10;
    int step2 = b * 5;
    int step3 = step1 - step2;
    int step4 = step3 + 100;
    int step5 = step4 / 2;
    int step6 = step5 % 50;
    return step6;
}

// Test with negative result constants
__attribute__((annotate("oc"))) int test_negative_calc(int x)
{
    int a = x - 100;         // May produce negative
    int b = a + 50;          // Adjust
    return b;
}

int main(int argc, char *argv[])
{
    printf("=== Opaque Constants (OC) Obfuscation Test ===\n\n");

    // Test zero constants
    printf("test_zero_constants(42):\n");
    int zero_result = test_zero_constants(42);
    printf("  Result: %d (expected: 42)\n", zero_result);

    // Test one constants
    printf("\ntest_one_constants(42):\n");
    int one_result = test_one_constants(42);
    printf("  Result: %d (expected: 42)\n", one_result);

    // Test small constants
    printf("\ntest_small_constants(10):\n");
    int small_result = test_small_constants(10);
    // (10 + 5 - 3) * 2 = 12 * 2 = 24
    printf("  Result: %d (expected: 24)\n", small_result);

    // Test large constants
    printf("\ntest_large_constants(0):\n");
    int large_result = test_large_constants(0);
    // 0 + 100 - 50 + 1000 = 1050
    printf("  Result: %d (expected: 1050)\n", large_result);

    // Test comparison constants
    printf("\ntest_comparison_constants tests:\n");
    printf("  x=15: %d (expected: 100)\n", test_comparison_constants(15));
    printf("  x=7:  %d (expected: 50)\n", test_comparison_constants(7));
    printf("  x=3:  %d (expected: 25)\n", test_comparison_constants(3));
    printf("  x=-1: %d (expected: 0)\n", test_comparison_constants(-1));

    // Test array constants
    printf("\ntest_array_constants():\n");
    int array_result = test_array_constants();
    // 10 + 20 + 30 + 40 + 50 = 150
    printf("  Result: %d (expected: 150)\n", array_result);

    // Test bitwise constants
    printf("\ntest_bitwise_constants(0x1234):\n");
    int bitwise_result = test_bitwise_constants(0x1234);
    // 0x1234 & 0xFF = 0x34
    // 0x34 | 0x100 = 0x134
    // 0x134 ^ 0x55 = 0x161
    // 0x161 << 2 = 0x584
    // 0x584 >> 1 = 0x2C2 = 706
    printf("  Result: %d (expected: 706)\n", bitwise_result);

    // Test probabilistic
    printf("\ntest_probabilistic(0):\n");
    int prob_result = test_probabilistic(0);
    // 0 + 10 + 20 + 30 + 40 = 100
    printf("  Result: %d (expected: 100)\n", prob_result);

    // Test min threshold
    printf("\ntest_min_threshold(0):\n");
    int thresh_result = test_min_threshold(0);
    // 0 + 5 + 15 + 3 + 100 = 123
    printf("  Result: %d (expected: 123)\n", thresh_result);

    // Test return constants
    printf("\ntest_return_constants tests:\n");
    printf("  x=0:  %d (expected: 0)\n", test_return_constants(0));
    printf("  x=1:  %d (expected: 1)\n", test_return_constants(1));
    printf("  x=5:  %d (expected: 42)\n", test_return_constants(5));
    printf("  x=20: %d (expected: 255)\n", test_return_constants(20));

    // Test complex calculation
    printf("\ncomplex_calculation(10, 5):\n");
    int complex_result = complex_calculation(10, 5);
    // step1 = 10 + 10 = 20
    // step2 = 5 * 5 = 25
    // step3 = 20 - 25 = -5
    // step4 = -5 + 100 = 95
    // step5 = 95 / 2 = 47
    // step6 = 47 % 50 = 47
    printf("  Result: %d (expected: 47)\n", complex_result);

    // Test negative calc
    printf("\ntest_negative_calc(50):\n");
    int neg_result = test_negative_calc(50);
    // 50 - 100 + 50 = 0
    printf("  Result: %d (expected: 0)\n", neg_result);

    printf("\n=== All tests completed ===\n");

    // Verify correctness
    int errors = 0;
    if (test_zero_constants(42) != 42)
        errors++;
    if (test_one_constants(42) != 42)
        errors++;
    if (test_small_constants(10) != 24)
        errors++;
    if (test_large_constants(0) != 1050)
        errors++;
    if (test_comparison_constants(15) != 100)
        errors++;
    if (test_comparison_constants(7) != 50)
        errors++;
    if (test_comparison_constants(3) != 25)
        errors++;
    if (test_comparison_constants(-1) != 0)
        errors++;
    if (test_array_constants() != 150)
        errors++;
    if (test_bitwise_constants(0x1234) != 706)
        errors++;
    if (test_probabilistic(0) != 100)
        errors++;
    if (test_min_threshold(0) != 123)
        errors++;
    if (test_return_constants(0) != 0)
        errors++;
    if (test_return_constants(1) != 1)
        errors++;
    if (test_return_constants(5) != 42)
        errors++;
    if (test_return_constants(20) != 255)
        errors++;
    if (complex_calculation(10, 5) != 47)
        errors++;
    if (test_negative_calc(50) != 0)
        errors++;

    if (errors > 0)
    {
        printf("\nERROR: %d test(s) failed!\n", errors);
        return 1;
    }

    printf("\nSUCCESS: All correctness checks passed!\n");
    return 0;
}
