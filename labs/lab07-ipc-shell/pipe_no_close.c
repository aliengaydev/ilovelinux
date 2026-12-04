#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/*
 * The child reads the pipe until EOF.
 *
 * ./pipe_no_close        -> child FORGETS to close its own copy of the write end:
 *                           read() never returns 0, the child blocks forever.
 * ./pipe_no_close fixed  -> child closes the write end, parent closes it after writing:
 *                           read() returns 0 (EOF) and everything finishes.
 */
int main(int argc, char *argv[])
{
    int fixed = (argc > 1 && strcmp(argv[1], "fixed") == 0);
    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        if (fixed) {
            close(pipefd[1]);
        }

        char buffer[64];
        ssize_t n;
        size_t total = 0;

        while ((n = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            total += (size_t)n;
            printf("Child: got %zd bytes\n", n);
            fflush(stdout);
        }
        if (n == -1) {
            perror("read");
            _exit(EXIT_FAILURE);
        }

        printf("Child: EOF reached, %zu bytes total\n", total);
        fflush(stdout);          /* _exit() does not flush stdio buffers */
        close(pipefd[0]);
        _exit(EXIT_SUCCESS);
    }

    close(pipefd[0]);

    const char message[] = "data through the pipe\n";
    if (write(pipefd[1], message, strlen(message)) == -1) {
        perror("write");
    }
    close(pipefd[1]);           /* parent's write end is closed in both modes */
    printf("Parent: wrote message and closed its write end, waiting...\n");
    fflush(stdout);

    waitpid(pid, NULL, 0);
    printf("Parent: child finished\n");
    return EXIT_SUCCESS;
}
