#include "minishell.h"

#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t g_interrupted = 0;

char *get_cwd(void)
{
    size_t size = 256;

    for (;;) {
        char *buf = malloc(size);
        if (buf == NULL) {
            perror("malloc");
            return NULL;
        }
        if (getcwd(buf, size) != NULL)
            return buf;
        if (errno != ERANGE) {
            perror("getcwd");
            free(buf);
            return NULL;
        }
        free(buf);
        size *= 2;
    }
}

static void handle_sigint(int signo)
{
    ssize_t written;
    const char newline[] = "\n";

    (void)signo;
    g_interrupted = 1;
    written = write(STDOUT_FILENO, newline, sizeof(newline) - 1);
    (void)written;
}

static int install_sigint_handler(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sa.sa_flags = 0;
    if (sigemptyset(&sa.sa_mask) == -1) {
        perror("sigemptyset");
        return -1;
    }
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        return -1;
    }
    return 0;
}

static int has_nonspace(const char *line)
{
    for (; *line != '\0'; line++) {
        if (!isspace((unsigned char)*line))
            return 1;
    }
    return 0;
}

int main(void)
{
    if (install_sigint_handler() == -1)
        return 1;

    history_load();

    for (;;) {
        char *cwd = get_cwd();
        if (cwd == NULL) {
            history_free();
            return 1;
        }
        printf("%s$ ", cwd);
        fflush(stdout);
        free(cwd);

        char *line = NULL;
        size_t capacity = 0;
        errno = 0;
        ssize_t length = getline(&line, &capacity, stdin);
        if (length == -1) {
            if (feof(stdin)) {
                printf("\n");
                free(line);
                break;
            }
            if (errno == EINTR) {
                clearerr(stdin);
                g_interrupted = 0;
                free(line);
                continue;
            }
            perror("getline");
            free(line);
            history_free();
            return 1;
        }

        if (length > 0 && line[length - 1] == '\n')
            line[length - 1] = '\0';

        if (has_nonspace(line))
            history_add(line);

        char **argv = NULL;
        int argc = parse_line(line, &argv);
        free(line);
        if (argc < 0)
            continue;
        if (argc == 0)
            continue;

        int should_exit = 0;
        int status = run_builtin(argv, &should_exit);
        if (status == -1)
            status = execute_external(argv);
        free_argv(argv);
        if (should_exit) {
            history_free();
            return status;
        }
    }

    history_free();
    return 0;
}
