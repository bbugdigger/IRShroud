#include <stdio.h>
#include <stdlib.h>

// Test Basic Block Splitting (BBS) obfuscation
// BBS splits large basic blocks into smaller ones and shuffles them

__attribute__((annotate("bbs:2,5,10,80")))
int compute_checksum(const char* str) {
    int sum = 0;
    int len = 0;
    int xor_val = 0;
    int mult = 1;

    // This creates a large basic block that will be split
    while (*str) {
        sum += *str;
        xor_val ^= *str;
        mult *= (*str % 10) + 1;
        len++;
        str++;
    }

    // More operations to create larger blocks
    sum = sum * 31;
    xor_val = xor_val ^ (len * 17);
    mult = mult % 1000000;

    return (sum + xor_val + mult) % 65536;
}

__attribute__((annotate("bbs:1,3,8,100")))
int matrix_trace(int size) {
    // Simulates computing trace of a matrix (sum of diagonal elements)
    int trace = 0;
    int off_diagonal = 0;
    int row_sum = 0;
    int col_sum = 0;

    for (int i = 0; i < size; i++) {
        // Diagonal element would be i*size + i
        trace += (i * size + i) % 100;
        row_sum += i * 3;
        col_sum += i * 7;
        off_diagonal += (i + 1) * 2;
    }

    // Combine results
    int result = trace;
    result += row_sum / (size + 1);
    result -= col_sum / (size + 2);
    result ^= off_diagonal;

    return result;
}

__attribute__((annotate("bbs:2,4,12,90")))
int complex_calculation(int a, int b, int c) {
    // Multiple operations that create a large basic block
    int x = a + b;
    int y = b - c;
    int z = a * c;

    int r1 = x * y;
    int r2 = y + z;
    int r3 = z - x;

    int s1 = r1 ^ r2;
    int s2 = r2 | r3;
    int s3 = r3 & r1;

    int t1 = s1 + s2 + s3;
    int t2 = s1 * s2 - s3;
    int t3 = (s1 - s2) * s3;

    int result = t1 ^ t2 ^ t3;
    result += (a + b + c) * 17;
    result ^= (a * b * c) % 1000;

    return result;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: %s <string> [size] [a b c]\n", argv[0]);
        printf("Tests Basic Block Splitting obfuscation\n");
        return 1;
    }

    printf("Testing BBS obfuscation\n");

    // Test checksum
    printf("Checksum of '%s' = %d\n", argv[1], compute_checksum(argv[1]));

    // Test matrix trace
    int size = (argc > 2) ? atoi(argv[2]) : 5;
    printf("Matrix trace (size=%d) = %d\n", size, matrix_trace(size));

    // Test complex calculation
    int a = (argc > 3) ? atoi(argv[3]) : 10;
    int b = (argc > 4) ? atoi(argv[4]) : 20;
    int c = (argc > 5) ? atoi(argv[5]) : 30;
    printf("Complex calc(%d, %d, %d) = %d\n", a, b, c, complex_calculation(a, b, c));

    return 0;
}
