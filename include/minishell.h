#ifndef MINISHELL_H
#define MINISHELL_H

#include <stddef.h>

/*
 * Return a malloc'd string containing the current working directory.
 * Returns NULL on error, with errno set. The caller must free the result.
 */
char *get_cwd(void);

typedef enum {
    REDIR_IN,
    REDIR_OUT,
    REDIR_APPEND
} RedirType;

typedef struct {
    RedirType type;
    char *target;
} Redirection;

typedef struct {
    char **argv;
    size_t argc;
    Redirection *redirs;
    size_t redir_count;
} Command;

/*
 * Parse a line into a command (arguments plus redirections). Returns 0 on
 * success and -1 on syntax or allocation error. The caller releases the
 * command with free_command().
 */
int parse_line(const char *line, Command *cmd);

/* Free the memory owned by a Command. */
void free_command(Command *cmd);

/* Return 1 if name is a built-in command, 0 otherwise. */
int is_builtin(const char *name);

/*
 * Run a built-in command. Returns the command's exit status, or -1 if argv[0]
 * is not a built-in. Sets *should_exit to 1 when the shell should terminate.
 */
int run_builtin(char **argv, int *should_exit);

/*
 * Run a command: built-in, external program, or redirection-only command.
 * Sets *should_exit to 1 when the shell should terminate. Returns the
 * command's exit status.
 */
int execute_command(const Command *cmd, int *should_exit);

/* Load history from ~/.minishell_history into memory. */
void history_load(void);

/* Add a line to history in memory and append it to ~/.minishell_history. */
void history_add(const char *line);

/* Print all history entries, numbered from 1. */
void history_print(void);

/* Release all memory held by the history module. */
void history_free(void);

#endif /* MINISHELL_H */
