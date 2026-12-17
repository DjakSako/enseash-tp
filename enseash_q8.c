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
#define PIPE_ERR_MSG "pipe failed\n"
#define PIPE_SYNTAX_ERR_MSG "missing command around '|'\n"
#define EXIT_CMD "exit"
#define DELIMS " \t"
#define PIPE_SYMBOL '|'
#define PIPE_READ_END 0
#define PIPE_WRITE_END 1
#define MAX_MSG_LEN 256
#define MAX_CMD_LEN 1024
#define MAX_PROMPT_LEN 96
#define MAX_ARGS 64
#define FILE_MODE 0644
#define NS_PER_MS 1000000L
#define MS_PER_SEC 1000L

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

/* Return true if the user typed "exit" */
static bool is_exit_command(const char *cmd) {
    return strncmp(cmd, EXIT_CMD, sizeof(EXIT_CMD)) == 0;
}

/* Split the command into words; argv ends with NULL as execvp() expects */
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

/*
 * Apply '<' and '>' redirections, then remove them (and their file name)
 * from argv. Returns false on error or if no command is left.
 */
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

/* Difference between two times, in milliseconds */
static long elapsed_ms(const struct timespec *start, const struct timespec *end) {
    long sec_diff = end->tv_sec - start->tv_sec;
    long nsec_diff = end->tv_nsec - start->tv_nsec;
    long total_ms = sec_diff * MS_PER_SEC + nsec_diff / NS_PER_MS;
    return (total_ms < 0) ? 0 : total_ms;
}

/* Build the prompt with the exit code (or signal) and the duration of the last command */
static void format_prompt(char *prompt, size_t size, child_status_kind_t kind, int value, long ms) {
    if (kind == STATUS_EXIT) {
        snprintf(prompt, size, "enseash [exit:%d|%ldms] %% ", value, ms);
    } else if (kind == STATUS_SIGNAL) {
        snprintf(prompt, size, "enseash [sign:%d|%ldms] %% ", value, ms);
    } else {
        snprintf(prompt, size, "%s", BASE_PROMPT);
    }
}

/* Decode the status filled by waitpid() into an exit code or a signal number */
static void save_status(int status, child_status_kind_t *kind, int *value) {
    if (WIFEXITED(status)) {
        *kind = STATUS_EXIT;
        *value = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        *kind = STATUS_SIGNAL;
        *value = WTERMSIG(status);
    }
}

/* In a child process: apply redirections and replace the process with the command */
static void exec_in_child(char *argv[]) {
    if (!setup_redirections(argv)) {
        write_all(STDERR_FILENO, REDIR_ERR_MSG);
        _exit(EXIT_FAILURE);
    }
    execvp(argv[0], argv);
    _exit(EXIT_FAILURE); /* only reached if execvp failed */
}

/*
 * Look for '|' in the command line. If found, cut the line there:
 * cmd keeps the left command and the right command is returned.
 * Returns NULL when there is no pipe.
 */
static char *split_pipeline(char *cmd, size_t max_len) {
    size_t len = strnlen(cmd, max_len);

    for (size_t i = 0; i < len; i++) {
        if (cmd[i] == PIPE_SYMBOL) {
            cmd[i] = '\0';
            return cmd + i + 1;
        }
    }
    return NULL;
}

/* Run a single command (with arguments and redirections) */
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
        exec_in_child(argv);
    }

    int status = 0;
    if (waitpid(pid, &status, 0) > 0 && clock_gettime(CLOCK_MONOTONIC, &end) == 0) {
        *ms = elapsed_ms(&start, &end);
        save_status(status, kind, value);
    }
}

/*
 * Run "left | right": the output of the left command becomes
 * the input of the right command, through a pipe.
 * The prompt shows the status of the right command, like bash.
 */
static void run_pipeline(char *left_cmd, char *right_cmd,
                         child_status_kind_t *kind, int *value, long *ms) {
    char *left_argv[MAX_ARGS];
    char *right_argv[MAX_ARGS];

    if (parse_args(left_cmd, left_argv, MAX_ARGS) == 0
        || parse_args(right_cmd, right_argv, MAX_ARGS) == 0) {
        write_all(STDERR_FILENO, PIPE_SYNTAX_ERR_MSG);
        return;
    }

    struct timespec start = {0};
    struct timespec end = {0};

    if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
        write_all(STDERR_FILENO, CLOCK_ERR_MSG);
        return;
    }

    /* pipe_fd[0] is the read end, pipe_fd[1] is the write end */
    int pipe_fd[2];
    if (pipe(pipe_fd) < 0) {
        write_all(STDERR_FILENO, PIPE_ERR_MSG);
        return;
    }

    pid_t left_pid = fork();
    if (left_pid < 0) {
        write_all(STDERR_FILENO, FORK_ERR_MSG);
        close(pipe_fd[PIPE_READ_END]);
        close(pipe_fd[PIPE_WRITE_END]);
        return;
    }

    if (left_pid == 0) {
        /* Left child: its standard output goes into the pipe */
        dup2(pipe_fd[PIPE_WRITE_END], STDOUT_FILENO);
        close(pipe_fd[PIPE_READ_END]);
        close(pipe_fd[PIPE_WRITE_END]);
        exec_in_child(left_argv);
    }

    pid_t right_pid = fork();
    if (right_pid < 0) {
        write_all(STDERR_FILENO, FORK_ERR_MSG);
        close(pipe_fd[PIPE_READ_END]);
        close(pipe_fd[PIPE_WRITE_END]);
        waitpid(left_pid, NULL, 0);
        return;
    }

    if (right_pid == 0) {
        /* Right child: its standard input comes from the pipe */
        dup2(pipe_fd[PIPE_READ_END], STDIN_FILENO);
        close(pipe_fd[PIPE_READ_END]);
        close(pipe_fd[PIPE_WRITE_END]);
        exec_in_child(right_argv);
    }

    /*
     * Parent: close both ends. If the write end stayed open here,
     * the right command would never see the end of its input.
     */
    close(pipe_fd[PIPE_READ_END]);
    close(pipe_fd[PIPE_WRITE_END]);

    int left_status = 0;
    int right_status = 0;
    waitpid(left_pid, &left_status, 0);
    if (waitpid(right_pid, &right_status, 0) > 0 && clock_gettime(CLOCK_MONOTONIC, &end) == 0) {
        *ms = elapsed_ms(&start, &end);
        save_status(right_status, kind, value);
    }
}

int main(void) {
    char cmd[MAX_CMD_LEN];
    char prompt[MAX_PROMPT_LEN];
    child_status_kind_t kind = STATUS_NONE;
    int value = 0;
    long ms = 0;

    write_all(STDOUT_FILENO, WELCOME_MSG);

    /* REPL: show prompt, read command, run it, repeat */
    while (true) {
        format_prompt(prompt, sizeof(prompt), kind, value, ms);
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

        if (is_exit_command(cmd)) {
            write_all(STDOUT_FILENO, BYE_MSG);
            break;
        }

        if (cmd[0] == '\0') {
            continue;
        }

        char *right_cmd = split_pipeline(cmd, MAX_CMD_LEN);
        if (right_cmd != NULL) {
            run_pipeline(cmd, right_cmd, &kind, &value, &ms);
        } else {
            run_command(cmd, &kind, &value, &ms);
        }
    }

    return EXIT_SUCCESS;
}
