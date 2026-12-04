#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * ./file_offset        -> two reads in a row (offset moves forward)
 * ./file_offset seek   -> lseek(fd, 0, SEEK_SET) between the reads (task 12)
 */
int main(int argc, char *argv[])
{
    int use_seek = (argc > 1 && strcmp(argv[1], "seek") == 0);
    char buffer[6];

    int fd = open("input.txt", O_RDONLY);
    if (fd == -1) {
        perror("open");
        return EXIT_FAILURE;
    }

    ssize_t n1 = read(fd, buffer, 5);
    if (n1 > 0) {
        buffer[n1] = '\0';
        printf("First:  [%s]  offset now = %ld\n", buffer, (long)lseek(fd, 0, SEEK_CUR));
    }

    if (use_seek) {
        if (lseek(fd, 0, SEEK_SET) == -1) {
            perror("lseek");
        }
        printf("lseek(fd, 0, SEEK_SET) -> offset = %ld\n", (long)lseek(fd, 0, SEEK_CUR));
    }

    ssize_t n2 = read(fd, buffer, 5);
    if (n2 > 0) {
        buffer[n2] = '\0';
        printf("Second: [%s]  offset now = %ld\n", buffer, (long)lseek(fd, 0, SEEK_CUR));
    }

    close(fd);
    return EXIT_SUCCESS;
}
