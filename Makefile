CC = cc
CFLAGS = -std=c11 -Wall -Wextra -Werror -g -D_POSIX_C_SOURCE=200809L
CPPFLAGS = -Iinclude
TARGET = minishell
SRCS = $(wildcard src/*.c)
OBJS = $(SRCS:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@

src/%.o: src/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
