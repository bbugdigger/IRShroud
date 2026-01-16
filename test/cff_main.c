#include <stdio.h>
#include <stdlib.h>

// Test Control Flow Flattening (CFF) obfuscation
// CFF transforms the function's control flow into a dispatcher-based switch loop

__attribute__((annotate("cff:1")))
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

__attribute__((annotate("cff:1")))
int sum_to_n(int n) {
    int sum = 0;
    for (int i = 1; i <= n; i++) {
        sum += i;
    }
    return sum;
}

__attribute__((annotate("cff:1")))
int factorial(int n) {
    if (n <= 1) return 1;
    int result = 1;
    for (int i = 2; i <= n; i++) {
        result *= i;
    }
    return result;
}

__attribute__((annotate("cff:1")))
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

__attribute__((annotate("cff:1")))
int gcd(int a, int b) {
    while (b != 0) {
        int temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Usage: %s <number>\n", argv[0]);
        printf("Tests Control Flow Flattening obfuscation\n");
        return 1;
    }

    int n = atoi(argv[1]);

    printf("Testing CFF obfuscation with n=%d\n", n);
    printf("classify(%d) = %d\n", n, classify(n));
    printf("sum_to_n(%d) = %d\n", n, sum_to_n(n));
    printf("factorial(%d) = %d\n", n, factorial(n));
    printf("fibonacci(%d) = %d\n", n, fibonacci(n));
    printf("gcd(%d, 12) = %d\n", n, gcd(n, 12));

    return 0;
}
