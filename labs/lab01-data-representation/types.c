#include <stdio.h>

int main(void)
{
    printf("%-10s %6s %6s\n", "Type", "bytes", "bits");
    printf("%-10s %6zu %6zu\n", "char", sizeof(char), sizeof(char) * 8);
    printf("%-10s %6zu %6zu\n", "short", sizeof(short), sizeof(short) * 8);
    printf("%-10s %6zu %6zu\n", "int", sizeof(int), sizeof(int) * 8);
    printf("%-10s %6zu %6zu\n", "long", sizeof(long), sizeof(long) * 8);
    printf("%-10s %6zu %6zu\n", "long long", sizeof(long long), sizeof(long long) * 8);
    printf("%-10s %6zu %6zu\n", "float", sizeof(float), sizeof(float) * 8);
    printf("%-10s %6zu %6zu\n", "double", sizeof(double), sizeof(double) * 8);
    printf("%-10s %6zu %6zu\n", "void *", sizeof(void *), sizeof(void *) * 8);
    return 0;
}
