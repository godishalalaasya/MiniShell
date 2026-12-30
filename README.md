# MiniShell

A simplified Unix shell written in C, built to learn how processes, system calls and file descriptors work in Linux.

## Features

Built in this order. A box is ticked only once the stage builds and passes its test.

- [x] **1. Prompt:** show the current directory and read a line of input
- [x] **2. `pwd`:** print the working directory using `getcwd()`
- [x] **3. `cd`:** change directory using `chdir()`; no argument goes to `$HOME`
- [x] **4. External commands:** run programs such as `ls` using `fork()`, `execvp()` and `waitpid()`
- [x] **5. `exit`:** quit, with an optional status code
- [x] **6. History:** a `history` command, saved to `~/.minishell_history`
- [x] **7. Redirection:** `<`, `>` and `>>` using `open()` and `dup2()`
- [x] **8. Pipes:** one or more, e.g. `ls | grep txt | wc -l`

All eight stages are implemented and tested.

## Requirements

- Linux, C11 and POSIX only
- No `readline` and no `system()`
- Compiles cleanly with `-Wall -Wextra -Werror -g`
- `cd` and `exit` run inside the shell process
- Every system call is checked, with errors reported using `perror()`
- Empty input, extra spaces and `Ctrl+D` are handled
- `Ctrl+C` does not kill the shell
- Quoted arguments work, e.g. `echo "hello world"`
- No memory leaks or unclosed file descriptors

## Project Structure

```
MiniShell/
├── Makefile
├── README.md
├── include/        # header files
└── src/
    ├── main.c      # main loop and prompt
    ├── parser.c    # splits input into commands and arguments
    ├── builtins.c  # pwd, cd, exit, history
    ├── executor.c  # processes, redirection, pipes
    └── history.c   # stores and loads history
```

## Build and Run

```bash
make
./minishell
make clean
```

## Testing

```bash
pwd
cd /tmp
ls -l
echo "hello world" > out.txt
cat < out.txt
echo again >> out.txt
ls | grep txt | wc -l
history
exit
```
