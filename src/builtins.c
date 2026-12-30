#include "minishell.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int builtin_cd(char **argv)
{
    const char *path;

    if (argv[1] == NULL) {
        path = getenv("HOME");
        if (path == NULL || path[0] == '\0') {
            fprintf(stderr, "minishell: cd: HOME not set\n");
            return 1;
        }
    } else if (argv[2] != NULL) {
        fprintf(stderr, "minishell: cd: too many arguments\n");
        return 1;
    } else {
        path = argv[1];
    }

    if (chdir(path) == -1) {
        perror("cd");
        return 1;
    }
    return 0;
}

static int builtin_exit(char **argv, int *should_exit)
{
    int status = 0;

    if (argv[1] != NULL && argv[2] != NULL) {
        fprintf(stderr, "minishell: exit: too many arguments\n");
        return 1;
    }

    if (argv[1] != NULL) {
        char *end = NULL;
        errno = 0;
        long value = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || errno == ERANGE) {
            fprintf(stderr, "minishell: exit: %s: numeric argument required\n",
                    argv[1]);
            *should_exit = 1;
            return 2;
        }
        status = (int)((unsigned long)value & 0xFFUL);
    }

    *should_exit = 1;
    return status;
}

int is_builtin(const char *name)
{
    return strcmp(name, "pwd") == 0 || strcmp(name, "cd") == 0 ||
           strcmp(name, "history") == 0 || strcmp(name, "exit") == 0;
}

int run_builtin(char **argv, int *should_exit)
{
    *should_exit = 0;

    if (strcmp(argv[0], "pwd") == 0) {
        char *cwd = get_cwd();
        if (cwd == NULL)
            return 1;
        printf("%s\n", cwd);
        free(cwd);
        return 0;
    }
    if (strcmp(argv[0], "cd") == 0)
        return builtin_cd(argv);
    if (strcmp(argv[0], "history") == 0) {
        history_print();
        return 0;
    }
    if (strcmp(argv[0], "exit") == 0)
        return builtin_exit(argv, should_exit);
    return -1;
}
