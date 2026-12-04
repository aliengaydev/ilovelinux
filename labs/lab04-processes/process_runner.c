#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/*
 * Usage: ./process_runner PROGRAM [ARGS...]
 *
 * fork() -> child prints its PID/PPID and exec()s PROGRAM
 *        -> parent waits with waitpid() and reports how the child ended.
 */
int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s PROGRAM [ARGS...]\n", argv[0]);
        return EXIT_FAILURE;
    }

    printf("Parent PID: %d\n", getpid());
    printf("Creating child...\n");
    fflush(stdout); /* do not duplicate buffered text into the child */

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        printf("Child PID: %d\n", getpid());
        printf("Child PPID: %d\n", getppid());
        printf("Executing: %s\n", argv[1]);
        fflush(stdout);

        execvp(argv[1], &argv[1]);

        /* reached only if exec failed */
        fprintf(stderr, "execvp(%s): %s\n", argv[1], strerror(errno));
        _exit(127);
    }

    printf("Parent: created child %d\n", pid);
    fflush(stdout);

    int status;
    pid_t finished;
    do {
        finished = waitpid(pid, &status, 0);
    } while (finished == -1 && errno == EINTR);

    if (finished == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    printf("Child %d completed\n", pid);
    if (WIFEXITED(status)) {
        printf("Exit status: %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("Terminated by signal: %d (%s)\n",
               WTERMSIG(status), strsignal(WTERMSIG(status)));
    }

    printf("Parent continues\n");
    return EXIT_SUCCESS;
}
