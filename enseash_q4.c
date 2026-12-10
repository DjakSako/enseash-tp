#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define BYE_MSG "Bye bye...\n"
#define BASE_PROMPT "enseash % "
#define FORK_ERR_MSG "fork failed\n"
#define EXIT_CMD "exit"
#define MAX_MSG_LEN 256
#define MAX_CMD_LEN 1024
#define MAX_PROMPT_LEN 64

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

static void format_prompt(char *prompt, size_t size, child_status_kind_t kind, int value) {
    if (kind == STATUS_EXIT) {
        snprintf(prompt, size, "enseash [exit:%d] %% ", value);
    } else if (kind == STATUS_SIGNAL) {
        snprintf(prompt, size, "enseash [sign:%d] %% ", value);
    } else {
        snprintf(prompt, size, "%s", BASE_PROMPT);
    }
}

static void run_simple_command(char *cmd, child_status_kind_t *kind, int *value) {
    pid_t pid = fork();
    if (pid < 0) {
        write_all(STDERR_FILENO, FORK_ERR_MSG);
        return;
    }

    if (pid == 0) {
        char *const argv[] = {cmd, NULL};
        execvp(cmd, argv);
        _exit(EXIT_FAILURE);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) > 0) {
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

    write_all(STDOUT_FILENO, WELCOME_MSG);

    while (true) {
        format_prompt(prompt, sizeof(prompt), kind, value);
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

        run_simple_command(cmd, &kind, &value);
    }

    return EXIT_SUCCESS;
}
