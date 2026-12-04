#include <stdio.h>

/*
 * Weighted range sum:
 * takes two numbers, orders them so that low <= high,
 * then walks from low to high and adds every value
 * multiplied by 3 (the "weight").
 */
int weighted_range(int x, int y)
{
    int low;
    int high;

    if (x < y) {
        low = x;
        high = y;
    } else {
        low = y;
        high = x;
    }

    int total = 0;
    for (int k = low; k <= high; k++) {
        total = total + k * 3;
    }
    return total;
}

int main(void)
{
    int result = weighted_range(7, 2);
    printf("weighted_range(7, 2) = %d\n", result);
    return 0;
}
