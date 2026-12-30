#include "minishell.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void free_argv(char **argv)
{
    if (argv == NULL)
        return;
    for (size_t i = 0; argv[i] != NULL; i++)
        free(argv[i]);
    free(argv);
}

void free_command(Command *cmd)
{
    if (cmd == NULL)
        return;
    free_argv(cmd->argv);
    for (size_t i = 0; i < cmd->redir_count; i++)
        free(cmd->redirs[i].target);
    free(cmd->redirs);
    cmd->argv = NULL;
    cmd->argc = 0;
    cmd->redirs = NULL;
    cmd->redir_count = 0;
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

static int append_redir(Command *cmd, RedirType type, const char *target)
{
    Redirection *new_redirs =
        realloc(cmd->redirs, (cmd->redir_count + 1) * sizeof(*new_redirs));
    if (new_redirs == NULL) {
        perror("realloc");
        return -1;
    }
    cmd->redirs = new_redirs;

    char *copy = strdup(target);
    if (copy == NULL) {
        perror("strdup");
        return -1;
    }
    cmd->redirs[cmd->redir_count].type = type;
    cmd->redirs[cmd->redir_count].target = copy;
    cmd->redir_count++;
    return 0;
}

/*
 * Parse one word starting at *p, honouring quotes and backslash escapes.
 * Stops at whitespace or an unquoted redirection operator.
 * Returns 1 if a word was parsed (possibly empty from ""), 0 if no word was
 * present, and -1 on an unmatched quote.
 */
static int parse_word(const char **p, char *token)
{
    size_t len = 0;
    int started = 0;

    while (**p != '\0' && !isspace((unsigned char)**p) && **p != '<' &&
           **p != '>') {
        if (**p == '\'' || **p == '"') {
            char quote = **p;
            (*p)++;
            started = 1;
            while (**p != '\0' && **p != quote) {
                token[len++] = **p;
                (*p)++;
            }
            if (**p == '\0') {
                fprintf(stderr, "minishell: syntax error: unmatched %c\n",
                        quote);
                return -1;
            }
            (*p)++;
        } else if (**p == '\\' && (*p)[1] != '\0') {
            (*p)++;
            token[len++] = **p;
            (*p)++;
            started = 1;
        } else {
            token[len++] = **p;
            (*p)++;
            started = 1;
        }
    }

    token[len] = '\0';
    return started ? 1 : 0;
}

int parse_line(const char *line, Command *cmd)
{
    cmd->argv = NULL;
    cmd->argc = 0;
    cmd->redirs = NULL;
    cmd->redir_count = 0;

    size_t line_len = strlen(line);
    char *token = malloc(line_len + 1);
    if (token == NULL) {
        perror("malloc");
        return -1;
    }

    size_t argv_capacity = 0;
    const char *p = line;

    while (*p != '\0') {
        while (*p != '\0' && isspace((unsigned char)*p))
            p++;
        if (*p == '\0')
            break;

        if (*p == '<' || *p == '>') {
            RedirType type;
            if (*p == '<') {
                type = REDIR_IN;
                p++;
            } else if (p[1] == '>') {
                type = REDIR_APPEND;
                p += 2;
            } else {
                type = REDIR_OUT;
                p++;
            }

            while (*p != '\0' && isspace((unsigned char)*p))
                p++;
            if (*p == '\0' || *p == '<' || *p == '>') {
                fprintf(stderr,
                        "minishell: syntax error: expected filename after "
                        "redirection\n");
                free(token);
                free_command(cmd);
                return -1;
            }

            int result = parse_word(&p, token);
            if (result == -1) {
                free(token);
                free_command(cmd);
                return -1;
            }
            if (result == 0 || append_redir(cmd, type, token) == -1) {
                free(token);
                free_command(cmd);
                return -1;
            }
            continue;
        }

        int result = parse_word(&p, token);
        if (result == -1) {
            free(token);
            free_command(cmd);
            return -1;
        }
        if (result == 1 &&
            append_arg(&cmd->argv, &cmd->argc, &argv_capacity, token) == -1) {
            free(token);
            free_command(cmd);
            return -1;
        }
    }

    free(token);
    return 0;
}
