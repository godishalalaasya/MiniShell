#ifndef MINISHELL_H
#define MINISHELL_H

/*
 * Return a malloc'd string containing the current working directory.
 * Returns NULL on error, with errno set. The caller must free the result.
 */
char *get_cwd(void);

/*
 * Split a line into a NULL-terminated argument vector, honouring single and
 * double quotes. On success returns the argument count and stores the vector
 * in *argv_out (NULL when the count is 0). Returns -1 on syntax or allocation
 * error. The caller releases the vector with free_argv().
 */
int parse_line(const char *line, char ***argv_out);

/* Free an argument vector returned by parse_line(). */
void free_argv(char **argv);

/*
 * Run a built-in command. Returns the command's exit status, or -1 if argv[0]
 * is not a built-in. Sets *should_exit to 1 when the shell should terminate.
 */
int run_builtin(char **argv, int *should_exit);

/*
 * Run an external command by forking and executing it. Returns the command's
 * exit status (128 + signal number if it was killed by a signal), or 1 if the
 * process could not be started.
 */
int execute_external(char **argv);

#endif /* MINISHELL_H */
