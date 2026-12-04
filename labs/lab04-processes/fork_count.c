#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

/* Task 15: two consecutive fork() calls -> 4 processes.
   wait() loop is added only so the terminal output is not mixed with the prompt. */
int main(void)
{
    fork();
    fork();

    printf("PID=%d PPID=%d\n", getpid(), getppid());
    fflush(stdout);

    while (wait(NULL) > 0) {
        /* reap all children of this process */
    }
    return 0;
}
