#include <stdio.h>
#include <stdlib.h>

// Test Merge Functions (MF) obfuscation
// MF combines multiple functions into a single dispatcher function
// Functions with the same group ID are merged together

// Group 1: Arithmetic operations - these will be merged into one dispatcher
__attribute__((annotate("mf:1")))
int add_values(int a, int b) {
    int result = a + b;
    // Add some complexity
    if (result < 0) {
        result = -result;
    }
    return result;
}

__attribute__((annotate("mf:1")))
int subtract_values(int a, int b) {
    int result = a - b;
    // Add some complexity
    if (result > 1000) {
        result = result % 1000;
    }
    return result;
}

__attribute__((annotate("mf:1")))
int multiply_values(int a, int b) {
    int result = a * b;
    // Prevent overflow issues in test
    if (result > 100000) {
        result = result % 100000;
    }
    return result;
}

__attribute__((annotate("mf:1")))
int divide_values(int a, int b) {
    if (b == 0) {
        return 0;
    }
    int result = a / b;
    return result;
}

// Group 2: String/data operations - these will be merged separately
__attribute__((annotate("mf:2")))
int count_chars(const char *str) {
    int count = 0;
    while (str && *str) {
        count++;
        str++;
    }
    return count;
}

__attribute__((annotate("mf:2")))
int sum_chars(const char *str) {
    int sum = 0;
    while (str && *str) {
        sum += (unsigned char)*str;
        str++;
    }
    return sum;
}

__attribute__((annotate("mf:2")))
int hash_string(const char *str) {
    unsigned int hash = 0;
    while (str && *str) {
        hash = hash * 31 + (unsigned char)*str;
        str++;
    }
    return (int)(hash & 0x7FFFFFFF);
}

// Group 3: Comparison operations
__attribute__((annotate("mf:3")))
int max_of_two(int a, int b) {
    return (a > b) ? a : b;
}

__attribute__((annotate("mf:3")))
int min_of_two(int a, int b) {
    return (a < b) ? a : b;
}

__attribute__((annotate("mf:3")))
int clamp_value(int val, int min_val, int max_val) {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

// Regular function that uses the merged functions
// This tests that call sites are properly rewritten
int calculate_stats(int a, int b, int c) {
    // These calls will be rewritten to use the merged dispatcher
    int sum = add_values(a, add_values(b, c));
    int diff = subtract_values(a, b);
    int prod = multiply_values(b, c);
    int quot = divide_values(sum, 3);
    
    int maximum = max_of_two(max_of_two(a, b), c);
    int minimum = min_of_two(min_of_two(a, b), c);
    
    int clamped = clamp_value(sum, minimum, maximum);
    
    return clamped + diff + prod / 10 + quot;
}

int analyze_string(const char *str) {
    // These calls will be rewritten to use the merged dispatcher
    int len = count_chars(str);
    int total = sum_chars(str);
    int hash = hash_string(str);
    
    return len + (total % 1000) + (hash % 10000);
}

int main(int argc, char *argv[]) {
    printf("Testing Merge Functions (MF) obfuscation\n");
    printf("==========================================\n\n");
    
    // Test arithmetic group
    int a = (argc > 1) ? atoi(argv[1]) : 15;
    int b = (argc > 2) ? atoi(argv[2]) : 7;
    int c = (argc > 3) ? atoi(argv[3]) : 3;
    
    printf("Testing arithmetic operations (Group 1):\n");
    printf("  add_values(%d, %d) = %d\n", a, b, add_values(a, b));
    printf("  subtract_values(%d, %d) = %d\n", a, b, subtract_values(a, b));
    printf("  multiply_values(%d, %d) = %d\n", a, b, multiply_values(a, b));
    printf("  divide_values(%d, %d) = %d\n", a, b, divide_values(a, b));
    
    // Test string group
    const char *test_str = (argc > 4) ? argv[4] : "Hello, World!";
    printf("\nTesting string operations (Group 2):\n");
    printf("  String: \"%s\"\n", test_str);
    printf("  count_chars = %d\n", count_chars(test_str));
    printf("  sum_chars = %d\n", sum_chars(test_str));
    printf("  hash_string = %d\n", hash_string(test_str));
    
    // Test comparison group
    printf("\nTesting comparison operations (Group 3):\n");
    printf("  max_of_two(%d, %d) = %d\n", a, b, max_of_two(a, b));
    printf("  min_of_two(%d, %d) = %d\n", a, b, min_of_two(a, b));
    printf("  clamp_value(%d, %d, %d) = %d\n", 50, a, b, clamp_value(50, a, b));
    
    // Test combined operations
    printf("\nTesting combined operations:\n");
    printf("  calculate_stats(%d, %d, %d) = %d\n", a, b, c, calculate_stats(a, b, c));
    printf("  analyze_string(\"%s\") = %d\n", test_str, analyze_string(test_str));
    
    printf("\n==========================================\n");
    printf("Merge Functions test complete!\n");
    
    return 0;
}
