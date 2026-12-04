#include <stdio.h>
#include <stdint.h>

int main(void)
{
    uint32_t value = 0x12345678;
    unsigned char *p = (unsigned char *)&value;

    printf("value = 0x%08X\n", value);
    printf("%-18s %s\n", "Address", "Value");
    for (size_t i = 0; i < sizeof(value); i++) {
        printf("%-18p 0x%02X   (byte %zu)\n", (void *)&p[i], p[i], i);
    }
    return 0;
}
