#include "minishell.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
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
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return 1;
}

int execute_command(const Command *cmd, int *should_exit)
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
