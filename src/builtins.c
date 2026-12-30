#include "minishell.h"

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

int run_builtin(char **argv)
{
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
    return -1;
}
