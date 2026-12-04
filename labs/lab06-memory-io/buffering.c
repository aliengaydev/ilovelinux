#include <stdio.h>
#include <string.h>
#include <unistd.h>

/*
 * ./buffering        -> printf A,B,C then write D (task 15)
 * ./buffering flush  -> fflush(stdout) before write D (task 16)
 */
int main(int argc, char *argv[])
{
    int do_flush = (argc > 1 && strcmp(argv[1], "flush") == 0);

    printf("A");
    printf("B");
    printf("C");

    if (do_flush) {
        fflush(stdout);
    }

    write(STDOUT_FILENO, "D", 1);
    return 0;
}
