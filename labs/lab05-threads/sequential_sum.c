#include <stdio.h>
#include <stdlib.h>

#define DEFAULT_N 1000000L

int main(int argc, char *argv[])
{
    long n = DEFAULT_N;
    if (argc > 1) {
        n = strtol(argv[1], NULL, 10);
        if (n < 1) {
            fprintf(stderr, "Usage: %s [N >= 1]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    long total = 0;
    for (long i = 1; i <= n; i++) {
        total += i;
    }

    printf("Sequential result: %ld\n", total);
    printf("Expected result: %ld\n", n * (n + 1) / 2);
    return EXIT_SUCCESS;
}
