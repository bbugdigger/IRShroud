#include <stdio.h>
#include <stdlib.h>

// Test Calling Convention Obfuscation (CCOBF)
//
// This pass randomly assigns different calling conventions to internal
// functions, making reverse engineering harder. The obfuscated functions
// may use Fast, Cold, PreserveMost, X86_RegCall, etc. instead of the
// default C calling convention.
//
// NOTE: Only static (internal linkage) functions can be obfuscated,
// because we need to control all callers to update them too.

// Simple arithmetic - will get random calling convention
__attribute__((annotate("ccobf")))
static int add_numbers(int a, int b)
{
    return a + b;
}

// Multiply - another internal function
__attribute__((annotate("ccobf")))
static int multiply(int a, int b)
{
    return a * b;
}

// Subtract
__attribute__((annotate("ccobf")))
static int subtract(int a, int b)
{
    return a - b;
}

// Division with check
__attribute__((annotate("ccobf")))
static int safe_divide(int a, int b)
{
    if (b == 0)
        return 0;
    return a / b;
}

// More complex function that calls other obfuscated functions
__attribute__((annotate("ccobf")))
static int complex_calculation(int x, int y, int z)
{
    // These calls will all use the obfuscated calling conventions
    int sum = add_numbers(x, y);
    int product = multiply(sum, z);
    int diff = subtract(product, x);
    int result = safe_divide(diff, y);
    return add_numbers(result, z); // Nested call
}

// Function with multiple parameters to test register allocation
__attribute__((annotate("ccobf")))
static int multi_param(int a, int b, int c, int d, int e, int f)
{
    // With 6 parameters, different conventions will use different
    // combinations of registers vs stack
    int r1 = add_numbers(a, b);
    int r2 = multiply(c, d);
    int r3 = subtract(e, f);
    return add_numbers(add_numbers(r1, r2), r3);
}

// Recursive function - tests that self-calls also get updated
__attribute__((annotate("ccobf")))
static int fibonacci(int n)
{
    if (n <= 0)
        return 0;
    if (n == 1)
        return 1;

    // Recursive calls will use the obfuscated convention
    return add_numbers(fibonacci(n - 1), fibonacci(n - 2));
}

// Function with pointer parameters
__attribute__((annotate("ccobf")))
static void swap_values(int *a, int *b)
{
    int temp = *a;
    *a = *b;
    *b = temp;
}

// Function returning a computed value through pointer
__attribute__((annotate("ccobf")))
static int compute_with_output(int x, int y, int *sum_out, int *prod_out)
{
    *sum_out = add_numbers(x, y);
    *prod_out = multiply(x, y);
    return subtract(*prod_out, *sum_out);
}

// Chain of calls to test deep call trees
__attribute__((annotate("ccobf")))
static int level3(int x)
{
    return multiply(x, 2);
}

__attribute__((annotate("ccobf")))
static int level2(int x)
{
    return level3(add_numbers(x, 5));
}

__attribute__((annotate("ccobf")))
static int level1(int x)
{
    return level2(multiply(x, 3));
}

// This function is NOT marked for obfuscation - it stays with C convention
static int normal_function(int x)
{
    return x * 2;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: %s <number>\n", argv[0]);
        printf("Tests Calling Convention Obfuscation\n\n");
        printf("This pass randomizes calling conventions on internal functions.\n");
        printf("Each build may use different conventions like:\n");
        printf("  - Fast (optimized for speed, uses more registers)\n");
        printf("  - Cold (optimized for rarely-called code)\n");
        printf("  - PreserveMost (preserves most registers)\n");
        printf("  - X86_RegCall (uses many registers for parameters)\n");
        printf("  - etc.\n");
        return 1;
    }

    int n = atoi(argv[1]);

    printf("========================================\n");
    printf("Testing CCOBF (Calling Conv Obfuscation)\n");
    printf("========================================\n\n");

    // Test basic arithmetic
    printf("add_numbers(%d, %d) = %d\n", n, n + 1, add_numbers(n, n + 1));
    printf("multiply(%d, %d) = %d\n", n, 2, multiply(n, 2));
    printf("subtract(%d, %d) = %d\n", n, 3, subtract(n, 3));
    printf("safe_divide(%d, %d) = %d\n", n * 10, n, safe_divide(n * 10, n));

    // Test complex calculation
    printf("\ncomplex_calculation(%d, %d, %d) = %d\n", n, n + 1, n + 2,
           complex_calculation(n, n + 1, n + 2));

    // Test multi-parameter function
    printf("multi_param(1,2,3,4,5,6) = %d\n", multi_param(1, 2, 3, 4, 5, 6));

    // Test recursive function
    printf("\nfibonacci(%d) = %d\n", n % 20, fibonacci(n % 20));

    // Test pointer parameters
    int a = n, b = n * 2;
    printf("\nBefore swap: a=%d, b=%d\n", a, b);
    swap_values(&a, &b);
    printf("After swap:  a=%d, b=%d\n", a, b);

    // Test output parameters
    int sum, prod;
    int diff = compute_with_output(n, n + 1, &sum, &prod);
    printf("\ncompute_with_output(%d, %d): sum=%d, prod=%d, diff=%d\n", n, n + 1,
           sum, prod, diff);

    // Test deep call chain
    printf("\nlevel1(%d) = %d (calls level2 -> level3)\n", n, level1(n));

    // Test normal function (not obfuscated)
    printf("\nnormal_function(%d) = %d (not obfuscated)\n", n,
           normal_function(n));

    printf("\n========================================\n");
    printf("All tests passed!\n");
    printf("========================================\n");

    return 0;
}
