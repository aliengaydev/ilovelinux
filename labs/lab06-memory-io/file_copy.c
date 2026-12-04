#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define BUFFER_SIZE 4096

/* Writes exactly `count` bytes, retrying after partial writes and EINTR.
   Returns 0 on success, -1 on error (errno is set). */
static int write_all(int fd, const char *buffer, size_t count)
{
    size_t total_written = 0;

    while (total_written < count) {
        ssize_t written = write(fd, buffer + total_written, count - total_written);
        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        total_written += (size_t)written;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <source> <destination>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int source = open(argv[1], O_RDONLY);
    if (source == -1) {
        perror("open source");
        return EXIT_FAILURE;
    }

    int destination = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (destination == -1) {
        perror("open destination");
        close(source);                 /* do not leak the source descriptor */
        return EXIT_FAILURE;
    }

    int status = EXIT_SUCCESS;
    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;

    for (;;) {
        bytes_read = read(source, buffer, sizeof(buffer));
        if (bytes_read == -1 && errno == EINTR) {
            continue;
        }
        if (bytes_read <= 0) {
            break;                     /* 0 = EOF, -1 = error */
        }
        if (write_all(destination, buffer, (size_t)bytes_read) == -1) {
            perror("write");
            status = EXIT_FAILURE;
            break;
        }
    }

    if (bytes_read == -1) {
        perror("read");
        status = EXIT_FAILURE;
    }

    if (close(source) == -1) {
        perror("close source");
        status = EXIT_FAILURE;
    }
    if (close(destination) == -1) {    /* errors may surface only on close */
        perror("close destination");
        status = EXIT_FAILURE;
    }

    return status;
}
