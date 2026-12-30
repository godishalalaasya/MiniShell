#include "minishell.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    return -1;
}
