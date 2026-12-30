#include "minishell.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void reset_signals_in_child(void)
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_DFL;
    if (sigemptyset(&sa.sa_mask) == -1) {
        perror("sigemptyset");
        _exit(1);
    }
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        _exit(1);
    }
}

static int apply_redirections(const Command *cmd)
{
    for (size_t i = 0; i < cmd->redir_count; i++) {
        const Redirection *redir = &cmd->redirs[i];
        int flags;
        int target_fd;

        if (redir->type == REDIR_IN) {
            flags = O_RDONLY;
            target_fd = STDIN_FILENO;
        } else if (redir->type == REDIR_OUT) {
            flags = O_WRONLY | O_CREAT | O_TRUNC;
            target_fd = STDOUT_FILENO;
        } else {
            flags = O_WRONLY | O_CREAT | O_APPEND;
            target_fd = STDOUT_FILENO;
        }

        int fd = open(redir->target, flags, 0666);
        if (fd == -1) {
            perror(redir->target);
            return -1;
        }

        if (fd != target_fd) {
            if (dup2(fd, target_fd) == -1) {
                perror("dup2");
                if (close(fd) == -1)
                    perror("close");
                return -1;
            }
            if (close(fd) == -1) {
                perror("close");
                return -1;
            }
        }
    }
    return 0;
}

static int restore_fd(int target, int saved)
{
    int result = 0;

    if (dup2(saved, target) == -1) {
        perror("dup2");
        result = -1;
    }
    if (close(saved) == -1) {
        perror("close");
        result = -1;
    }
    return result;
}

static int execute_redirections_only(const Command *cmd)
{
    for (size_t i = 0; i < cmd->redir_count; i++) {
        const Redirection *redir = &cmd->redirs[i];
        int flags;

        if (redir->type == REDIR_IN)
            flags = O_RDONLY;
        else if (redir->type == REDIR_OUT)
            flags = O_WRONLY | O_CREAT | O_TRUNC;
        else
            flags = O_WRONLY | O_CREAT | O_APPEND;

        int fd = open(redir->target, flags, 0666);
        if (fd == -1) {
            perror(redir->target);
            return 1;
        }
        if (close(fd) == -1) {
            perror("close");
            return 1;
        }
    }
    return 0;
}

static int execute_builtin(const Command *cmd, int *should_exit)
{
    if (cmd->redir_count == 0)
        return run_builtin(cmd->argv, should_exit);

    if (fflush(stdout) == EOF) {
        perror("fflush");
        return 1;
    }

    int saved_in = dup(STDIN_FILENO);
    if (saved_in == -1) {
        perror("dup");
        return 1;
    }
    int saved_out = dup(STDOUT_FILENO);
    if (saved_out == -1) {
        perror("dup");
        if (close(saved_in) == -1)
            perror("close");
        return 1;
    }

    if (apply_redirections(cmd) == -1) {
        (void)restore_fd(STDIN_FILENO, saved_in);
        (void)restore_fd(STDOUT_FILENO, saved_out);
        return 1;
    }

    int status = run_builtin(cmd->argv, should_exit);

    if (fflush(stdout) == EOF) {
        perror("fflush");
        status = 1;
    }
    if (restore_fd(STDIN_FILENO, saved_in) == -1)
        status = 1;
    if (restore_fd(STDOUT_FILENO, saved_out) == -1)
        status = 1;
    return status;
}

static int decode_status(int status)
{
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
}

static int execute_external(const Command *cmd)
{
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        reset_signals_in_child();
        if (apply_redirections(cmd) == -1)
            _exit(1);
        execvp(cmd->argv[0], cmd->argv);
        perror(cmd->argv[0]);
        _exit(127);
    }

    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        perror("waitpid");
        return 1;
    }
    return decode_status(status);
}

static int execute_command(const Command *cmd, int *should_exit)
{
    *should_exit = 0;

    if (cmd->argc == 0) {
        if (cmd->redir_count > 0)
            return execute_redirections_only(cmd);
        return 0;
    }

    if (is_builtin(cmd->argv[0]))
        return execute_builtin(cmd, should_exit);
    return execute_external(cmd);
}

static int run_child_command(const Command *cmd)
{
    if (cmd->argc == 0)
        return 0;

    if (is_builtin(cmd->argv[0])) {
        int should_exit = 0;
        int status = run_builtin(cmd->argv, &should_exit);
        if (fflush(stdout) == EOF) {
            perror("fflush");
            status = 1;
        }
        return status;
    }

    execvp(cmd->argv[0], cmd->argv);
    perror(cmd->argv[0]);
    return 127;
}

static void close_pipes(int (*pipes)[2], size_t count)
{
    for (size_t i = 0; i < count; i++) {
        if (close(pipes[i][0]) == -1)
            perror("close");
        if (close(pipes[i][1]) == -1)
            perror("close");
    }
}

static int execute_pipeline_multi(const Pipeline *pipeline)
{
    size_t count = pipeline->command_count;
    size_t pipe_count = count - 1;

    int (*pipes)[2] = malloc(pipe_count * sizeof(*pipes));
    if (pipes == NULL) {
        perror("malloc");
        return 1;
    }

    size_t created = 0;
    for (size_t i = 0; i < pipe_count; i++) {
        if (pipe(pipes[i]) == -1) {
            perror("pipe");
            close_pipes(pipes, created);
            free(pipes);
            return 1;
        }
        created++;
    }

    pid_t *pids = malloc(count * sizeof(*pids));
    if (pids == NULL) {
        perror("malloc");
        close_pipes(pipes, pipe_count);
        free(pipes);
        return 1;
    }

    size_t forked = 0;
    for (size_t i = 0; i < count; i++) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            close_pipes(pipes, pipe_count);
            for (size_t j = 0; j < forked; j++) {
                pid_t waited;
                do {
                    waited = waitpid(pids[j], NULL, 0);
                } while (waited == -1 && errno == EINTR);
                if (waited == -1)
                    perror("waitpid");
            }
            free(pids);
            free(pipes);
            return 1;
        }

        if (pid == 0) {
            reset_signals_in_child();

            if (i > 0) {
                if (dup2(pipes[i - 1][0], STDIN_FILENO) == -1) {
                    perror("dup2");
                    _exit(1);
                }
            }
            if (i < pipe_count) {
                if (dup2(pipes[i][1], STDOUT_FILENO) == -1) {
                    perror("dup2");
                    _exit(1);
                }
            }

            close_pipes(pipes, pipe_count);

            if (apply_redirections(&pipeline->commands[i]) == -1)
                _exit(1);

            _exit(run_child_command(&pipeline->commands[i]));
        }

        pids[forked++] = pid;
    }

    close_pipes(pipes, pipe_count);

    int last_status = 0;
    for (size_t i = 0; i < forked; i++) {
        int status = 0;
        pid_t waited;
        do {
            waited = waitpid(pids[i], &status, 0);
        } while (waited == -1 && errno == EINTR);

        if (waited == -1) {
            perror("waitpid");
            if (i == forked - 1)
                last_status = 1;
            continue;
        }
        if (i == forked - 1)
            last_status = decode_status(status);
    }

    free(pids);
    free(pipes);
    return last_status;
}

int execute_pipeline(const Pipeline *pipeline, int *should_exit)
{
    *should_exit = 0;

    if (pipeline->command_count == 0)
        return 0;
    if (pipeline->command_count == 1)
        return execute_command(&pipeline->commands[0], should_exit);
    return execute_pipeline_multi(pipeline);
}
