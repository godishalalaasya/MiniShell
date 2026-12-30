#ifndef MINISHELL_H
#define MINISHELL_H

/*
 * Return a malloc'd string containing the current working directory.
 * Returns NULL on error, with errno set. The caller must free the result.
 */
char *get_cwd(void);

#endif /* MINISHELL_H */
