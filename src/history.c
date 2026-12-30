#include "minishell.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char **g_entries = NULL;
static size_t g_count = 0;
static size_t g_capacity = 0;
static char *g_path = NULL;

static char *build_history_path(void)
{
    const char *home = getenv("HOME");
    const char suffix[] = "/.minishell_history";

    if (home == NULL || home[0] == '\0')
        return NULL;

    size_t home_len = strlen(home);
    char *path = malloc(home_len + sizeof(suffix));
    if (path == NULL) {
        perror("malloc");
        return NULL;
    }
    memcpy(path, home, home_len);
    memcpy(path + home_len, suffix, sizeof(suffix));
    return path;
}

static int add_entry(const char *line)
{
    if (g_count == g_capacity) {
        size_t new_capacity = (g_capacity == 0) ? 16 : g_capacity * 2;
        char **new_entries =
            realloc(g_entries, new_capacity * sizeof(*new_entries));
        if (new_entries == NULL) {
            perror("realloc");
            return -1;
        }
        g_entries = new_entries;
        g_capacity = new_capacity;
    }

    char *copy = strdup(line);
    if (copy == NULL) {
        perror("strdup");
        return -1;
    }
    g_entries[g_count++] = copy;
    return 0;
}

static int write_all(int fd, const char *buf, size_t len)
{
    size_t written = 0;

    while (written < len) {
        ssize_t n = write(fd, buf + written, len - written);
        if (n == -1) {
            if (errno == EINTR)
                continue;
            perror("write");
            return -1;
        }
        written += (size_t)n;
    }
    return 0;
}

static void save_entry(const char *line)
{
    if (g_path == NULL)
        return;

    int fd = open(g_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd == -1) {
        perror("history");
        return;
    }

    if (write_all(fd, line, strlen(line)) == 0)
        (void)write_all(fd, "\n", 1);

    if (close(fd) == -1)
        perror("close");
}

void history_load(void)
{
    g_path = build_history_path();
    if (g_path == NULL)
        return;

    FILE *fp = fopen(g_path, "r");
    if (fp == NULL) {
        if (errno != ENOENT)
            perror("history");
        return;
    }

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    while ((length = getline(&line, &capacity, fp)) != -1) {
        if (length > 0 && line[length - 1] == '\n')
            line[length - 1] = '\0';
        if (line[0] != '\0')
            (void)add_entry(line);
    }
    if (ferror(fp))
        perror("history");
    free(line);

    if (fclose(fp) == -1)
        perror("fclose");
}

void history_add(const char *line)
{
    if (line == NULL || line[0] == '\0')
        return;
    if (add_entry(line) == -1)
        return;
    save_entry(line);
}

void history_print(void)
{
    for (size_t i = 0; i < g_count; i++)
        printf("%zu  %s\n", i + 1, g_entries[i]);
}

void history_free(void)
{
    for (size_t i = 0; i < g_count; i++)
        free(g_entries[i]);
    free(g_entries);
    free(g_path);
    g_entries = NULL;
    g_count = 0;
    g_capacity = 0;
    g_path = NULL;
}
