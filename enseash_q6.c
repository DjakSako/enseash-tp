#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define BYE_MSG "Bye bye...\n"
#define BASE_PROMPT "enseash % "
#define FORK_ERR_MSG "fork failed\n"
#define EXIT_CMD "exit"
#define MAX_MSG_LEN 256
#define MAX_CMD_LEN 1024
#define MAX_PROMPT_LEN 64
#define MAX_ARGS 64
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000

/* How the last command ended */
typedef enum {
    STATUS_NONE = 0,
    STATUS_EXIT,
    STATUS_SIGNAL
} child_status_kind_t;

/* Write the whole string, even if write() sends it in several parts */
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

/* Remove the '\n' left by read() at the end of the command */
static void trim_newline(char *buf, size_t max_len) {
    size_t len = strnlen(buf, max_len);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    }
}

/* Return true if the word is "exit" */
static bool is_exit_command(const char *cmd) {
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

/* Return true for characters that separate two arguments */
static bool is_separator(char c) {
    return c == ' ' || c == '\t';
}

/*
 * Split the command line into words, in place.
 * Each separator is replaced by '\0' and argv[i] points to the start of each word.
 * argv ends with NULL, as execvp() expects. Returns the number of words.
 */
static int parse_arguments(char *line, char *argv[], int max_args) {
    int argc = 0;
    bool in_word = false;

    for (char *p = line; *p != '\0'; p++) {
        if (is_separator(*p)) {
            *p = '\0';
            in_word = false;
        } else if (!in_word) {
            if (argc < max_args - 1) { /* keep one slot for NULL */
                argv[argc] = p;
                argc++;
            }
            in_word = true;
        }
    }
    argv[argc] = NULL;
    return argc;
}

/* Difference between two times, in milliseconds */
static long elapsed_time_ms(const struct timespec *start, const struct timespec *end) {
    return (end->tv_sec - start->tv_sec) * MS_PER_SEC
         + (end->tv_nsec - start->tv_nsec) / NS_PER_MS;
}

/* Build the prompt with the exit code (or signal) and the duration of the last command */
static void format_prompt(char *prompt, size_t size, child_status_kind_t kind,
                          int value, long elapsed_ms) {
    if (kind == STATUS_EXIT) {
        snprintf(prompt, size, "enseash [exit:%d|%ldms] %% ", value, elapsed_ms);
    } else if (kind == STATUS_SIGNAL) {
        snprintf(prompt, size, "enseash [sign:%d|%ldms] %% ", value, elapsed_ms);
    } else {
        snprintf(prompt, size, "%s", BASE_PROMPT);
    }
}

/* Run a command with its arguments, then save how it ended and how long it took */
static void run_command(char *argv[], child_status_kind_t *kind,
                        int *value, long *elapsed_ms) {
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    pid_t pid = fork();
    if (pid < 0) {
        write_all(STDERR_FILENO, FORK_ERR_MSG);
        return;
    }

    if (pid == 0) {
        /* Child: argv[0] is the program name, the rest are its arguments */
        execvp(argv[0], argv);
        _exit(EXIT_FAILURE); /* only reached if execvp failed */
    }

    /* Parent: wait for the child, then stop the timer */
    int status = 0;
    if (waitpid(pid, &status, 0) > 0) {
        clock_gettime(CLOCK_MONOTONIC, &end);
        *elapsed_ms = elapsed_time_ms(&start, &end);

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
    char *argv[MAX_ARGS];
    child_status_kind_t kind = STATUS_NONE;
    int value = 0;
    long elapsed_ms = 0;

    write_all(STDOUT_FILENO, WELCOME_MSG);

    /* REPL: show prompt, read command, run it, repeat */
    while (true) {
        format_prompt(prompt, sizeof(prompt), kind, value, elapsed_ms);
        write_all(STDOUT_FILENO, prompt);

        ssize_t n = read(STDIN_FILENO, cmd, MAX_CMD_LEN - 1);
        if (n == 0) { /* Ctrl+D */
            write_all(STDOUT_FILENO, BYE_MSG);
            break;
        }
        if (n < 0) {
            continue;
        }

        cmd[n] = '\0';
        trim_newline(cmd, MAX_CMD_LEN);

        int argc = parse_arguments(cmd, argv, MAX_ARGS);
        if (argc == 0) { /* empty line or only spaces */
            continue;
        }

        if (is_exit_command(argv[0])) {
            write_all(STDOUT_FILENO, BYE_MSG);
            break;
        }

        run_command(argv, &kind, &value, &elapsed_ms);
    }

    return EXIT_SUCCESS;
}
