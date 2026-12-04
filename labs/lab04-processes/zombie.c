#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/*
 * ./zombie        -> parent does NOT call wait(): child stays a zombie
 * ./zombie wait   -> parent calls wait(NULL): child is reaped
 */
int main(int argc, char *argv[])
{
    int reap = (argc > 1 && strcmp(argv[1], "wait") == 0);

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        printf("CHILD: PID=%d, exiting now\n", getpid());
        return 0;
    }

    printf("PARENT: PID=%d, child=%d\n", getpid(), pid);

    if (reap) {
        wait(NULL);
        printf("PARENT: child reaped with wait()\n");
    } else {
        printf("PARENT: sleeping without wait()\n");
    }
    fflush(stdout);

    sleep(60);
    return 0;
}
