#include <stdio.h>

void print_binary(unsigned char value)
{
    /* Start from bit 7 (most significant) so the output reads left to right
       the same way we write numbers: the highest bit first. */
    for (int i = 7; i >= 0; i--) {
        printf("%u", (value >> i) & 1u);
    }
}

int main(void)
{
    unsigned char values[] = {0, 1, 10, 65, 127, 128, 255};
    size_t count = sizeof(values) / sizeof(values[0]);

    for (size_t i = 0; i < count; i++) {
        printf("Decimal: %3u  Hex: 0x%02X  Binary: ", values[i], values[i]);
        print_binary(values[i]);
        printf("\n");
    }
    return 0;
}
