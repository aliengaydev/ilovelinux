#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    long page_size = sysconf(_SC_PAGESIZE);
    printf("Page size: %ld bytes\n", page_size);

    /* Optional: split an address (hex) into virtual page number + offset. */
    if (argc > 1) {
        unsigned long addr = strtoul(argv[1], NULL, 16);
        printf("Address:     0x%lx\n", addr);
        printf("Page number: 0x%lx\n", addr / (unsigned long)page_size);
        printf("Offset:      0x%lx (%lu)\n",
               addr % (unsigned long)page_size, addr % (unsigned long)page_size);
    }
    return 0;
}
