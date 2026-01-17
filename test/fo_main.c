#include <stdio.h>
#include <stdlib.h>

// Test Function Outline (FO) obfuscation
// FO extracts basic blocks into separate functions to fragment the CFG

// Function with high outline probability - most blocks will be extracted
__attribute__((annotate("fo:2,80")))
int process_data(int *data, int size) {
    int sum = 0;
    int max = data[0];
    int min = data[0];
    
    // This loop body will likely be outlined
    for (int i = 0; i < size; i++) {
        sum += data[i];
        
        // These conditionals create separate basic blocks
        if (data[i] > max) {
            max = data[i];
        }
        
        if (data[i] < min) {
            min = data[i];
        }
    }
    
    // More computation in separate blocks
    int avg = sum / size;
    int range = max - min;
    
    // Final computation
    return (avg * range) % 1000;
}

// Function with lower outline probability
__attribute__((annotate("fo:1,30")))
int compute_hash(const char *str) {
    unsigned int hash = 5381;
    int c;
    
    // Loop that may be partially outlined
    while ((c = *str++)) {
        hash = ((hash << 5) + hash) + c;
        
        // Additional blocks for outlining
        if (c >= 'A' && c <= 'Z') {
            hash ^= 0x20;
        }
        
        if (c >= '0' && c <= '9') {
            hash += c - '0';
        }
    }
    
    return hash & 0x7FFFFFFF;
}

// Function with multiple nested conditionals
__attribute__((annotate("fo:1,50")))
int classify_value(int value) {
    int category;
    int modifier = 0;
    
    // Multiple branches create outline candidates
    if (value < 0) {
        category = -1;
        modifier = -value;
    } else if (value == 0) {
        category = 0;
        modifier = 1;
    } else if (value < 10) {
        category = 1;
        modifier = value * 2;
    } else if (value < 100) {
        category = 2;
        modifier = value / 2;
    } else if (value < 1000) {
        category = 3;
        modifier = value % 100;
    } else {
        category = 4;
        modifier = value / 1000;
    }
    
    // More operations after classification
    int result = category * 1000 + modifier;
    
    if (result < 0) {
        result = -result;
    }
    
    return result;
}

// Function that performs matrix-like operations
__attribute__((annotate("fo:1,60")))
int matrix_operation(int a, int b, int c, int d) {
    // Simulated 2x2 matrix operations
    int det = a * d - b * c;
    int trace = a + d;
    
    // Conditional processing creates outline candidates
    int result;
    if (det > 0) {
        result = det + trace;
        
        // Nested block
        if (trace > 0) {
            result *= 2;
        } else {
            result += 100;
        }
    } else if (det < 0) {
        result = -det - trace;
        
        // Another nested block
        if (trace < 0) {
            result *= 3;
        } else {
            result += 200;
        }
    } else {
        // Singular matrix case
        result = trace * trace;
        
        if (trace == 0) {
            result = 1;
        }
    }
    
    return result % 10000;
}

int main(int argc, char *argv[]) {
    printf("Testing Function Outline (FO) obfuscation\n");
    printf("==========================================\n\n");
    
    // Test process_data
    int data[] = {5, 2, 8, 1, 9, 3, 7, 4, 6};
    int size = sizeof(data) / sizeof(data[0]);
    int result1 = process_data(data, size);
    printf("process_data result: %d\n", result1);
    
    // Test compute_hash
    const char *test_str = (argc > 1) ? argv[1] : "TestString123";
    int result2 = compute_hash(test_str);
    printf("compute_hash(\"%s\") = %d\n", test_str, result2);
    
    // Test classify_value with various inputs
    int test_values[] = {-50, 0, 5, 50, 500, 5000};
    printf("\nclassify_value results:\n");
    for (int i = 0; i < 6; i++) {
        printf("  classify_value(%d) = %d\n", 
               test_values[i], classify_value(test_values[i]));
    }
    
    // Test matrix_operation
    int a = (argc > 2) ? atoi(argv[2]) : 3;
    int b = (argc > 3) ? atoi(argv[3]) : 2;
    int c = (argc > 4) ? atoi(argv[4]) : 1;
    int d = (argc > 5) ? atoi(argv[5]) : 4;
    int result4 = matrix_operation(a, b, c, d);
    printf("\nmatrix_operation(%d, %d, %d, %d) = %d\n", a, b, c, d, result4);
    
    printf("\n==========================================\n");
    printf("Function Outline test complete!\n");
    
    return 0;
}
