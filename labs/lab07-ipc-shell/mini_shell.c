/*
 * mini_shell.c — a small educational shell.
 *
 * Supported:
 *   external commands          ls -l /tmp
 *   built-ins                  cd [dir], exit [code]
 *   output redirection         echo hello > output.txt
 *   one pipe                   ls -l | wc -l      (each side may not be empty)
 *   pipe + redirection         ls | wc -l > count.txt
 *
 * Signals: the shell ignores SIGINT (Ctrl+C), every child restores the default
 * action before exec, so Ctrl+C stops the foreground command, not the shell.
 *
 * Not supported on purpose (not CORE): quotes, $VAR, globbing, &&, ||, ;, &, >>, <, <<.
 */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_LINE 1024
#define MAX_ARGS 64

typedef struct {
    char *argv[MAX_ARGS + 1];   /* NULL-terminated */
    int argc;
    char *outfile;              /* target of '>' or NULL */
} Command;

/* ---------- parsing ---------- */

/* Copies `line` into `out`, putting spaces around '|' and '>' so that
   "echo hi>out.txt" and "ls|wc" are tokenized the same way as with spaces. */
static void space_operators(const char *line, char *out, size_t out_size)
{
    size_t j = 0;
    for (size_t i = 0; line[i] != '\0' && j + 4 < out_size; i++) {
        if (line[i] == '|' || line[i] == '>') {
            out[j++] = ' ';
            out[j++] = line[i];
            out[j++] = ' ';
        } else {
            out[j++] = line[i];
        }
    }
    out[j] = '\0';
}

/* Splits a segment (no '|') into argv and an optional "> file".
   Returns 0 on success, -1 on syntax error (message already printed). */
static int parse_command(char *segment, Command *cmd)
{
    cmd->argc = 0;
    cmd->outfile = NULL;

    char *saveptr = NULL;
    for (char *tok = strtok_r(segment, " \t", &saveptr);
         tok != NULL;
         tok = strtok_r(NULL, " \t", &saveptr)) {

        if (strcmp(tok, ">") == 0) {
            char *file = strtok_r(NULL, " \t", &saveptr);
            if (file == NULL || strcmp(file, ">") == 0 || strcmp(file, "|") == 0) {
                fprintf(stderr, "myshell: syntax error: expected file name after '>'\n");
                return -1;
            }
            if (cmd->outfile != NULL) {
                fprintf(stderr, "myshell: syntax error: only one '>' is supported\n");
                return -1;
            }
            cmd->outfile = file;
            continue;
        }

        if (cmd->argc == MAX_ARGS) {
            fprintf(stderr, "myshell: too many arguments (max %d)\n", MAX_ARGS);
            return -1;
        }
        cmd->argv[cmd->argc++] = tok;
    }

    cmd->argv[cmd->argc] = NULL;
    return 0;
}

/* ---------- child-side helpers (run only after fork) ---------- */

static void child_restore_signals(void)
{
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
}

/* open(outfile) -> dup2 onto stdout -> close. Exits the child on error. */
static void child_redirect_stdout(const char *outfile)
{
    int fd = open(outfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        fprintf(stderr, "myshell: %s: %s\n", outfile, strerror(errno));
        _exit(1);
    }
    if (dup2(fd, STDOUT_FILENO) == -1) {
        perror("myshell: dup2");
        _exit(1);
    }
    close(fd);
}

static void child_exec(Command *cmd)
{
    execvp(cmd->argv[0], cmd->argv);
    /* only reached if exec failed */
    fprintf(stderr, "myshell: %s: %s\n", cmd->argv[0], strerror(errno));
    _exit(errno == ENOENT ? 127 : 126);
}

/* ---------- parent-side helpers ---------- */

/* waitpid that survives EINTR. Returns the exit code (128+N if killed by signal N).
   Sets *interrupted when the child was stopped by Ctrl+C (SIGINT). */
static int wait_child(pid_t pid, int *interrupted)
{
    int status;
    pid_t r;

    do {
        r = waitpid(pid, &status, 0);
    } while (r == -1 && errno == EINTR);

    if (r == -1) {
        perror("myshell: waitpid");
        return 1;
    }
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        if (sig == SIGINT) {
            *interrupted = 1;
        } else if (sig != SIGPIPE) {   /* SIGPIPE is the normal end of e.g. "yes | head" */
            fprintf(stderr, "[terminated by signal %d: %s]\n", sig, strsignal(sig));
        }
        return 128 + sig;
    }
    return 1;
}

/* After Ctrl+C the cursor is right after "^C": move the next prompt to a new line once. */
static void finish_interrupted(int interrupted)
{
    if (interrupted) {
        write(STDOUT_FILENO, "\n", 1);
    }
}

/* ---------- built-ins ---------- */

/* Returns 1 if cmd was a built-in (and handled it), 0 otherwise.
   Sets *should_exit when the shell must terminate. */
static int run_builtin(Command *cmd, int *should_exit, int *exit_code)
{
    if (strcmp(cmd->argv[0], "exit") == 0) {
        *should_exit = 1;
        *exit_code = (cmd->argc > 1) ? atoi(cmd->argv[1]) : 0;
        return 1;
    }

    if (strcmp(cmd->argv[0], "cd") == 0) {
        const char *target = (cmd->argc > 1) ? cmd->argv[1] : getenv("HOME");
        if (target == NULL) {
            fprintf(stderr, "myshell: cd: HOME not set\n");
        } else if (chdir(target) == -1) {
            fprintf(stderr, "myshell: cd: %s: %s\n", target, strerror(errno));
        }
        return 1;
    }

    return 0;
}

/* ---------- execution ---------- */

static void run_simple(Command *cmd)
{
    pid_t pid = fork();
    if (pid == -1) {
        perror("myshell: fork");
        return;
    }

    if (pid == 0) {
        child_restore_signals();
        if (cmd->outfile != NULL) {
            child_redirect_stdout(cmd->outfile);
        }
        child_exec(cmd);
    }

    int interrupted = 0;
    wait_child(pid, &interrupted);
    finish_interrupted(interrupted);
}

static void run_pipeline(Command *left, Command *right)
{
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("myshell: pipe");
        return;
    }

    pid_t child1 = fork();
    if (child1 == -1) {
        perror("myshell: fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (child1 == 0) {
        child_restore_signals();
        if (dup2(pipefd[1], STDOUT_FILENO) == -1) {   /* stdout -> pipe write end */
            perror("myshell: dup2");
            _exit(1);
        }
        close(pipefd[0]);
        close(pipefd[1]);
        if (left->outfile != NULL) {                  /* explicit '>' wins over the pipe */
            child_redirect_stdout(left->outfile);
        }
        child_exec(left);
    }

    pid_t child2 = fork();
    if (child2 == -1) {
        perror("myshell: fork");
        close(pipefd[0]);
        close(pipefd[1]);
        int ignored = 0;
        wait_child(child1, &ignored);
        return;
    }

    if (child2 == 0) {
        child_restore_signals();
        if (dup2(pipefd[0], STDIN_FILENO) == -1) {    /* stdin <- pipe read end */
            perror("myshell: dup2");
            _exit(1);
        }
        close(pipefd[0]);
        close(pipefd[1]);
        if (right->outfile != NULL) {
            child_redirect_stdout(right->outfile);
        }
        child_exec(right);
    }

    /* The shell itself must not keep any pipe end open, otherwise the
       reader never sees EOF and the pipeline hangs. */
    close(pipefd[0]);
    close(pipefd[1]);

    int interrupted = 0;
    wait_child(child1, &interrupted);
    wait_child(child2, &interrupted);
    finish_interrupted(interrupted);
}

/* Parses and runs one input line. Returns 1 if the shell should exit. */
static int handle_line(char *line, int *exit_code)
{
    char spaced[MAX_LINE * 3];
    space_operators(line, spaced, sizeof(spaced));

    /* split on '|' (at most one) */
    char *bar = strchr(spaced, '|');
    char *right_part = NULL;
    if (bar != NULL) {
        *bar = '\0';
        right_part = bar + 1;
        if (strchr(right_part, '|') != NULL) {
            fprintf(stderr, "myshell: only one '|' is supported\n");
            return 0;
        }
    }

    Command left;
    if (parse_command(spaced, &left) == -1) {
        return 0;
    }

    if (right_part == NULL) {
        if (left.argc == 0) {
            if (left.outfile != NULL) {
                fprintf(stderr, "myshell: syntax error: missing command before '>'\n");
            }
            return 0;                                   /* empty line */
        }

        int should_exit = 0;
        if (run_builtin(&left, &should_exit, exit_code)) {
            return should_exit;
        }
        run_simple(&left);
        return 0;
    }

    Command right;
    if (parse_command(right_part, &right) == -1) {
        return 0;
    }
    if (left.argc == 0 || right.argc == 0) {
        fprintf(stderr, "myshell: syntax error: empty command around '|'\n");
        return 0;
    }

    run_pipeline(&left, &right);
    return 0;
}

int main(void)
{
    /* The shell survives Ctrl+C / Ctrl+\ ; children get the default actions back. */
    signal(SIGINT, SIG_IGN);
    signal(SIGQUIT, SIG_IGN);

    char line[MAX_LINE];
    int exit_code = 0;

    for (;;) {
        printf("myshell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {    /* Ctrl+D or read error */
            if (ferror(stdin) && errno == EINTR) {
                clearerr(stdin);
                continue;
            }
            printf("\n");
            break;
        }

        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
        } else if (len == sizeof(line) - 1) {
            fprintf(stderr, "myshell: line too long (max %d characters)\n", MAX_LINE - 2);
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {
                /* discard the rest of the line */
            }
            continue;
        }

        if (handle_line(line, &exit_code)) {
            break;
        }
    }

    return exit_code;
}
