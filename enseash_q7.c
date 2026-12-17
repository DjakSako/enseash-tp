#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define BYE_MSG "Bye bye...\n"
#define BASE_PROMPT "enseash % "
#define FORK_ERR_MSG "fork failed\n"
#define CLOCK_ERR_MSG "clock_gettime failed\n"
#define REDIR_ERR_MSG "redirection failed\n"
#define EXIT_CMD "exit"
#define DELIMS " \t"
#define MAX_MSG_LEN 256
#define MAX_CMD_LEN 1024
#define MAX_PROMPT_LEN 96
#define MAX_ARGS 64
#define FILE_MODE 0644
#define NS_PER_MS 1000000L
#define MS_PER_SEC 1000L

typedef enum {
    STATUS_NONE = 0,
    STATUS_EXIT,
    STATUS_SIGNAL
} child_status_kind_t;

static void write_all(int fd, const char *msg) {
    size_t len = strnlen(msg, MAX_MSG_LEN);
    size_t sent = 0;

    while (sent < len) {
        ssize_t written = write(fd, msg + sent, len - sent);
        if (written <= 0) {
            break;
        }
        sent += (size_t)written;
    }
}

static void trim_newline(char *buf, size_t max_len) {
    size_t len = strnlen(buf, max_len);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    }
}

static bool is_exit_command(const char *cmd) {
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

static size_t parse_args(char *cmd, char *argv[], size_t max_args) {
    size_t argc = 0;
    char *token = strtok(cmd, DELIMS);

    while (token != NULL && argc + 1 < max_args) {
        argv[argc++] = token;
        token = strtok(NULL, DELIMS);
    }
    argv[argc] = NULL;
    return argc;
}

static bool setup_redirections(char *argv[]) {
    size_t read_idx = 0;
    size_t write_idx = 0;

    while (argv[read_idx] != NULL) {
        if (strncmp(argv[read_idx], "<", 2) == 0) {
            if (argv[read_idx + 1] == NULL) {
                return false;
            }
            int fd = open(argv[read_idx + 1], O_RDONLY);
            if (fd < 0) {
                return false;
            }
            if (dup2(fd, STDIN_FILENO) < 0) {
                close(fd);
                return false;
            }
            close(fd);
            read_idx += 2;
        } else if (strncmp(argv[read_idx], ">", 2) == 0) {
            if (argv[read_idx + 1] == NULL) {
                return false;
            }
            int fd = open(argv[read_idx + 1], O_WRONLY | O_CREAT | O_TRUNC, FILE_MODE);
            if (fd < 0) {
                return false;
            }
            if (dup2(fd, STDOUT_FILENO) < 0) {
                close(fd);
                return false;
            }
            close(fd);
            read_idx += 2;
        } else {
            argv[write_idx++] = argv[read_idx++];
        }
    }

    argv[write_idx] = NULL;
    return write_idx > 0;
}

static long elapsed_ms(const struct timespec *start, const struct timespec *end) {
    long sec_diff = end->tv_sec - start->tv_sec;
    long nsec_diff = end->tv_nsec - start->tv_nsec;
    long total_ms = sec_diff * MS_PER_SEC + nsec_diff / NS_PER_MS;
    return (total_ms < 0) ? 0 : total_ms;
}

static void format_prompt(char *prompt, size_t size, child_status_kind_t kind, int value, long ms) {
    if (kind == STATUS_EXIT) {
        snprintf(prompt, size, "enseash [exit:%d|%ldms] %% ", value, ms);
    } else if (kind == STATUS_SIGNAL) {
        snprintf(prompt, size, "enseash [sign:%d|%ldms] %% ", value, ms);
    } else {
        snprintf(prompt, size, "%s", BASE_PROMPT);
    }
}

static void run_command(char *cmd, child_status_kind_t *kind, int *value, long *ms) {
    char *argv[MAX_ARGS];
    if (parse_args(cmd, argv, MAX_ARGS) == 0) {
        return;
    }

    struct timespec start = {0};
    struct timespec end = {0};

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        write_all(STDERR_FILENO, CLOCK_ERR_MSG);
        return;
    }

    pid_t pid = fork();
    if (pid < 0) {
        write_all(STDERR_FILENO, FORK_ERR_MSG);
        return;
    }

    if (pid == 0) {
        if (!setup_redirections(argv)) {
            write_all(STDERR_FILENO, REDIR_ERR_MSG);
            _exit(EXIT_FAILURE);
        }
        execvp(argv[0], argv);
        _exit(EXIT_FAILURE);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) > 0 && clock_gettime(CLOCK_MONOTONIC, &end) == 0) {
        *ms = elapsed_ms(&start, &end);
        if (WIFEXITED(status)) {
            *kind = STATUS_EXIT;
            *value = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            *kind = STATUS_SIGNAL;
            *value = WTERMSIG(status);
        }
    }
}

int main(void) {
    char cmd[MAX_CMD_LEN];
    char prompt[MAX_PROMPT_LEN];
    child_status_kind_t kind = STATUS_NONE;
    int value = 0;
    long ms = 0;

    write_all(STDOUT_FILENO, WELCOME_MSG);

    while (true) {
        format_prompt(prompt, sizeof(prompt), kind, value, ms);
        write_all(STDOUT_FILENO, prompt);

        ssize_t n = read(STDIN_FILENO, cmd, MAX_CMD_LEN - 1);
        if (n == 0) {
            write_all(STDOUT_FILENO, BYE_MSG);
            break;
        }
        if (n < 0) {
            continue;
        }

        cmd[n] = '\0';
        trim_newline(cmd, MAX_CMD_LEN);

        if (is_exit_command(cmd)) {
            write_all(STDOUT_FILENO, BYE_MSG);
            break;
        }

        if (cmd[0] == '\0') {
            continue;
        }

        run_command(cmd, &kind, &value, &ms);
    }

    return EXIT_SUCCESS;
}
