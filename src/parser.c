#include "minishell.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void free_argv(char **argv)
{
    if (argv == NULL)
        return;
    for (size_t i = 0; argv[i] != NULL; i++)
        free(argv[i]);
    free(argv);
}

static int append_arg(char ***argv, size_t *count, size_t *capacity,
                      const char *token)
{
    if (*count + 2 > *capacity) {
        size_t new_capacity = (*capacity == 0) ? 8 : *capacity * 2;
        char **new_argv = realloc(*argv, new_capacity * sizeof(*new_argv));
        if (new_argv == NULL) {
            perror("realloc");
            return -1;
        }
        *argv = new_argv;
        *capacity = new_capacity;
    }

    char *copy = strdup(token);
    if (copy == NULL) {
        perror("strdup");
        return -1;
    }
    (*argv)[*count] = copy;
    (*count)++;
    (*argv)[*count] = NULL;
    return 0;
}

int parse_line(const char *line, char ***argv_out)
{
    size_t line_len = strlen(line);
    char *token = malloc(line_len + 1);
    if (token == NULL) {
        perror("malloc");
        return -1;
    }

    char **argv = NULL;
    size_t count = 0;
    size_t capacity = 0;
    const char *p = line;

    while (*p != '\0') {
        while (*p != '\0' && isspace((unsigned char)*p))
            p++;
        if (*p == '\0')
            break;

        size_t token_len = 0;
        int started = 0;

        while (*p != '\0' && !isspace((unsigned char)*p)) {
            if (*p == '\'' || *p == '"') {
                char quote = *p++;
                started = 1;
                while (*p != '\0' && *p != quote) {
                    token[token_len++] = *p++;
                }
                if (*p == '\0') {
                    fprintf(stderr,
                            "minishell: syntax error: unmatched %c\n", quote);
                    free(token);
                    free_argv(argv);
                    return -1;
                }
                p++;
            } else if (*p == '\\' && p[1] != '\0') {
                p++;
                token[token_len++] = *p++;
                started = 1;
            } else {
                token[token_len++] = *p++;
                started = 1;
            }
        }

        if (started) {
            token[token_len] = '\0';
            if (append_arg(&argv, &count, &capacity, token) == -1) {
                free(token);
                free_argv(argv);
                return -1;
            }
        }
    }

    free(token);
    *argv_out = argv;
    return (int)count;
}
