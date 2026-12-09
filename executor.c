#include "shell.h"
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static bool is_executable_file(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return false;
    if (S_ISDIR(st.st_mode)) return false;
    return access(path, X_OK) == 0;
}

char *find_in_path(const char *cmd) {
    if (!cmd || !*cmd) return NULL;

    if (strchr(cmd, '/')) {
        return is_executable_file(cmd) ? strdup(cmd) : NULL;
    }

    const char *path_env = getenv("PATH");
    if (!path_env) return NULL;

    char *copy = strdup(path_env);
    char *saveptr = NULL;
    char *dir = strtok_r(copy, ":", &saveptr);

    while (dir) {
        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s/%s", dir, cmd);
        if (is_executable_file(full)) {
            free(copy);
            return strdup(full);
        }
        dir = strtok_r(NULL, ":", &saveptr);
    }

    free(copy);
    return NULL;
}

static bool apply_redirections(const Command *cmd, int *saved_out, int *saved_err) {
    *saved_out = -1;
    *saved_err = -1;

    if (cmd->stdout_file) {
        int flags = O_WRONLY | O_CREAT | (cmd->stdout_append ? O_APPEND : O_TRUNC);
        int fd = open(cmd->stdout_file, flags, 0644);
        if (fd < 0) {
            perror(cmd->stdout_file);
            return false;
        }
        *saved_out = dup(STDOUT_FILENO);
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }

    if (cmd->stderr_file) {
        int flags = O_WRONLY | O_CREAT | (cmd->stderr_append ? O_APPEND : O_TRUNC);
        int fd = open(cmd->stderr_file, flags, 0644);
        if (fd < 0) {
            perror(cmd->stderr_file);
            if (*saved_out >= 0) {
                dup2(*saved_out, STDOUT_FILENO);
                close(*saved_out);
                *saved_out = -1;
            }
            return false;
        }
        *saved_err = dup(STDERR_FILENO);
        dup2(fd, STDERR_FILENO);
        close(fd);
    }

    return true;
}

static void restore_redirections(int saved_out, int saved_err) {
    fflush(stdout);
    fflush(stderr);
    if (saved_out >= 0) {
        dup2(saved_out, STDOUT_FILENO);
        close(saved_out);
    }
    if (saved_err >= 0) {
        dup2(saved_err, STDERR_FILENO);
        close(saved_err);
    }
}

int execute_command(const Command *cmd) {
    int saved_out = -1, saved_err = -1;
    if (!apply_redirections(cmd, &saved_out, &saved_err)) {
        return 1;
    }

    int status = 0;
    if (is_builtin(cmd->argv[0])) {
        status = run_builtin(cmd);
    } else {
        char *path = find_in_path(cmd->argv[0]);
        if (!path) {
            fprintf(stderr, "%s: command not found\n", cmd->argv[0]);
            status = 127;
        } else {
            pid_t pid = fork();
            if (pid == 0) {
                execv(path, cmd->argv);
                perror("execv");
                _exit(127);
            } else if (pid > 0) {
                int wstatus = 0;
                waitpid(pid, &wstatus, 0);
                status = WIFEXITED(wstatus) ? WEXITSTATUS(wstatus) : 1;
            } else {
                perror("fork");
                status = 1;
            }
            free(path);
        }
    }

    restore_redirections(saved_out, saved_err);
    return status;
}
