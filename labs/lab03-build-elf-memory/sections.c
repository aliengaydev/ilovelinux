#include <stdio.h>

int initialized = 123;

/* For the .bss experiment (task 10) build with -DLARGE_BSS:
   the 4-byte variable is replaced by a 100000-element array. */
#ifdef LARGE_BSS
int large_array[100000];
#define UNINIT_VALUE large_array[0]
#else
int uninitialized;
#define UNINIT_VALUE uninitialized
#endif

static int static_initialized = 456;
static int static_uninitialized;
const char message[] = "Computer Systems";

int main(void)
{
    printf("%d %d %d %d %s\n",
           initialized,
           UNINIT_VALUE,
           static_initialized,
           static_uninitialized,
           message);
    return 0;
}
