#include <sys/types.h>
#include <sys/wait.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>

#define BUFFER_SIZE 1024
#define MAX_ARGS 100

typedef struct {
    char **commands;
    int size;
    int capacity;
} History;

char *my_strdup(const char *s) {
    char *copy = malloc(strlen(s) + 1);
    if (copy == NULL) {
        perror("error");
        exit(1);
    }
    strcpy(copy, s);
    return copy;
}

void init_history(History *history) {
    history->size = 0;
    history->capacity = 10;
    history->commands = malloc(history->capacity * sizeof(char *));
    if (history->commands == NULL) {
        perror("error");
        exit(1);
    }
}

void add_history(History *history, const char *command) {
    if (history->size == history->capacity) {
        history->capacity *= 2;
        char **tmp = realloc(history->commands, history->capacity * sizeof(char *));
        if (tmp == NULL) {
            perror("error");
            exit(1);
        }
        history->commands = tmp;
    }

    history->commands[history->size] = my_strdup(command);
    history->size++;
}

void print_history(const History *history) {
    for (int i = history->size - 1; i >= 0; i--) {
        printf("%d %s\n", i + 1, history->commands[i]);
    }
}

void clear_history(History *history) {
    for (int i = 0; i < history->size; i++) {
        free(history->commands[i]);
    }
    history->size = 0;
}

void free_history(History *history) {
    clear_history(history);
    free(history->commands);
}

int parse_command(char *line, char **args, int *run_background) {
    int count = 0;
    char *token = strtok(line, " \t\n");

    *run_background = 0;

    while (token != NULL && count < MAX_ARGS - 1) {
        args[count] = token;
        count++;
        token = strtok(NULL, " \t\n");
    }

    if (count > 0 && strcmp(args[count - 1], "&") == 0) {
        *run_background = 1;
        count--;
    }

    args[count] = NULL;
    return count;
}

int command_exists(char *cmd) {
    pid_t pid = fork();
    int status;

    if (pid < 0) {
        perror("error");
        return 0;
    }

    if (pid == 0) {
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull != -1) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execlp("which", "which", cmd, NULL);
        perror("error");
        exit(1);
    }

    waitpid(pid, &status, 0);
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

int main(void) {
    char line[BUFFER_SIZE];
    char original_line[BUFFER_SIZE];
    char *args[MAX_ARGS];
    History history;

    init_history(&history);

    while (1) {
        printf("my-shell> ");
        fflush(stdout);

        if (fgets(line, BUFFER_SIZE, stdin) == NULL) {
            break;
        }

        line[strcspn(line, "\n")] = '\0';

        if (strlen(line) == 0) {
            continue;
        }

        strcpy(original_line, line);

        int run_background = 0;
        int argc = parse_command(line, args, &run_background);

        if (argc == 0) {
            continue;
        }

        if (strcmp(args[0], "exit") == 0) {
            break;
        }

        add_history(&history, original_line);

        if (strcmp(args[0], "history") == 0) {
            print_history(&history);
            continue;
        }

        if (strcmp(args[0], "clear_history") == 0) {
            clear_history(&history);
            continue;
        }

        if (!command_exists(args[0])) {
            perror("error");
            continue;
        }

        pid_t pid = fork();

        if (pid < 0) {
            perror("error");
            continue;
        }

        if (pid == 0) {
            execvp(args[0], args);
            perror("error");
            exit(1);
        }

        if (!run_background) {
            waitpid(pid, NULL, 0);
        }
    }

    free_history(&history);
    return 0;
}
