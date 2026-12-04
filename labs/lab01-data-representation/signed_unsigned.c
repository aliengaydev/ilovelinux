#include <stdio.h>
#include <stdint.h>

static void print_binary(uint8_t value)
{
    for (int i = 7; i >= 0; i--) {
        printf("%u", (value >> i) & 1u);
    }
}

int main(void)
{
    int8_t signed_value = -1;
    uint8_t unsigned_value = 255;

    /* Look at the raw byte of each variable through an unsigned char view. */
    uint8_t signed_raw = *(uint8_t *)&signed_value;
    uint8_t unsigned_raw = *(uint8_t *)&unsigned_value;

    printf("int8_t  signed_value   = %4d  hex: 0x%02X  bits: ",
           signed_value, signed_raw);
    print_binary(signed_raw);
    printf("\n");

    printf("uint8_t unsigned_value = %4u  hex: 0x%02X  bits: ",
           unsigned_value, unsigned_raw);
    print_binary(unsigned_raw);
    printf("\n");

    printf("Same bits? %s\n", signed_raw == unsigned_raw ? "YES" : "NO");
    return 0;
}
