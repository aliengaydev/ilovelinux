#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * ./exec_basic          -> replaces itself with `echo` (task 10)
 * ./exec_basic pid      -> replaces itself with ./show_pid to compare PIDs (task 22)
 */
int main(int argc, char *argv[])
{
    printf("Before exec: PID=%d\n", getpid());
    fflush(stdout);

    if (argc > 1 && strcmp(argv[1], "pid") == 0) {
        execl("./show_pid", "show_pid", (char *)NULL);
        perror("execl");
        return EXIT_FAILURE;
    }

    execlp("echo", "echo", "Hello from exec!", (char *)NULL);

    perror("execlp");
    return EXIT_FAILURE;
}
