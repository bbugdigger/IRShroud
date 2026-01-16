#include <stdio.h>
#include <stdlib.h>

__attribute__((annotate("mba:2")))
int do_xor(int a, int b) {
    return a ^ b;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <a> <b>\n", argv[0]);
        printf("Computes a XOR b\n");
        return 1;
    }

    int a = atoi(argv[1]);
    int b = atoi(argv[2]);

    int result = do_xor(a, b);

    printf("%d ^ %d = %d\n", a, b, result);

    return 0;
}
