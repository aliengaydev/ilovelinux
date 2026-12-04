#include <stdio.h>
#include <stdlib.h>

int global_initialized = 2026;          /* .data */
int global_uninitialized;               /* .bss  */
static int static_initialized = 24;     /* .data */
static int static_uninitialized;        /* .bss  */

int square(int x)                       /* .text */
{
    return x * x;
}

int main(void)
{
    const char *literal = "KROK Computer Systems";   /* literal lives in .rodata */
    int local = square(7);                           /* stack */
    int *heap_value = malloc(sizeof(*heap_value));   /* heap  */

    if (heap_value == NULL) {
        perror("malloc");
        return EXIT_FAILURE;
    }
    *heap_value = local;

    printf("Code/function:        %p\n", (void *)square);
    printf("String literal:       %p\n", (void *)literal);
    printf("Global initialized:   %p\n", (void *)&global_initialized);
    printf("Static initialized:   %p\n", (void *)&static_initialized);
    printf("Global uninitialized: %p\n", (void *)&global_uninitialized);
    printf("Static uninitialized: %p\n", (void *)&static_uninitialized);
    printf("Heap allocation:      %p\n", (void *)heap_value);
    printf("Stack/local:          %p\n", (void *)&local);

    free(heap_value);
    return EXIT_SUCCESS;
}
