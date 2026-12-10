#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define WELCOME_MSG "Bienvenue dans le Shell ENSEA.\nPour quitter, tapez 'exit'.\n"
#define PROMPT_MSG "enseash % "
#define MAX_MSG_LEN 256

/* Write the full buffer to the given file descriptor to handle partial writes. */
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

int main(void) {
    write_all(STDOUT_FILENO, WELCOME_MSG);
    write_all(STDOUT_FILENO, PROMPT_MSG);

    return EXIT_SUCCESS;
}
