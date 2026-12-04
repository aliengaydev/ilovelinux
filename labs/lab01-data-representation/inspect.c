#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static void print_binary(unsigned char value)
{
    for (int i = 7; i >= 0; i--) {
        printf("%u", (value >> i) & 1u);
    }
}

static void inspect_byte(unsigned char value)
{
    printf("Decimal:     %u\n", value);
    printf("Hexadecimal: 0x%02X\n", value);
    printf("Binary:      ");
    print_binary(value);
    printf("\n");
    if (isprint(value)) {
        printf("Character:   %c\n", value);
    }
}

/* Determines byte order at run time instead of printing a fixed string. */
static const char *detect_byte_order(void)
{
    uint16_t probe = 0x0001;
    unsigned char first = *(unsigned char *)&probe;
    return first == 0x01 ? "Little-endian" : "Big-endian";
}

static void inspect_u32(uint32_t value)
{
    unsigned char *p = (unsigned char *)&value;

    printf("Value: 0x%08X\n", value);
    printf("Size:  %zu bytes\n", sizeof(value));
    printf("Memory:\n");
    for (size_t i = 0; i < sizeof(value); i++) {
        printf("  byte %zu: 0x%02X  (%p)\n", i, p[i], (void *)&p[i]);
    }
    printf("Byte order: %s\n", detect_byte_order());
}

int main(void)
{
    char line[64];
    char *end = NULL;

    printf("Enter value (0-255): ");
    if (fgets(line, sizeof(line), stdin) == NULL) {
        fprintf(stderr, "No input\n");
        return EXIT_FAILURE;
    }
    long value = strtol(line, &end, 0);
    if (end == line || value < 0 || value > 255) {
        fprintf(stderr, "Value must be a number from 0 to 255\n");
        return EXIT_FAILURE;
    }
    inspect_byte((unsigned char)value);

    printf("\nEnter 32-bit value (e.g. 0x12345678): ");
    if (fgets(line, sizeof(line), stdin) == NULL) {
        return EXIT_SUCCESS; /* the 32-bit part is optional */
    }
    unsigned long big = strtoul(line, &end, 0);
    if (end == line || big > 0xFFFFFFFFul) {
        fprintf(stderr, "Value must fit into 32 bits\n");
        return EXIT_FAILURE;
    }
    inspect_u32((uint32_t)big);
    return EXIT_SUCCESS;
}
