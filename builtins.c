#include "shell.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *BUILTINS[] = {
    "echo", "exit", "type", "pwd", "cd", "complete", NULL
};

bool is_builtin(const char *name) {
    for (int i = 0; BUILTINS[i]; i++) {
        if (strcmp(name, BUILTINS[i]) == 0) return true;
    }
    return false;
}

static int builtin_cd(const Command *cmd) {
    const char *arg = (cmd->argc > 1) ? cmd->argv[1] : "~";
    char path[PATH_MAX];

    if (arg[0] == '~' && (arg[1] == '\0' || arg[1] == '/')) {
        const char *home = getenv("HOME");
        if (!home) home = "";
        snprintf(path, sizeof(path), "%s%s", home, arg + 1);
    } else {
        snprintf(path, sizeof(path), "%s", arg);
    }

    if (chdir(path) != 0) {
        fprintf(stderr, "cd: %s: No such file or directory\n", arg);
        return 1;
    }
    return 0;
}

static int builtin_type(const Command *cmd) {
    if (cmd->argc < 2) return 0;
    const char *target = cmd->argv[1];
    if (is_builtin(target)) {
        printf("%s is a shell builtin\n", target);
        return 0;
    }
    char *path = find_in_path(target);
    if (path) {
        printf("%s is %s\n", target, path);
        free(path);
        return 0;
    }
    printf("%s: not found\n", target);
    return 1;
}

static int builtin_complete(const Command *cmd) {
    if (cmd->argc == 1 || (cmd->argc == 2 && strcmp(cmd->argv[1], "-p") == 0)) {
        comp_print(NULL);
        return 0;
    }

    if (strcmp(cmd->argv[1], "-p") == 0 && cmd->argc >= 3) {
        int rc = 0;
        for (int i = 2; i < cmd->argc; i++) {
            if (!comp_print(cmd->argv[i])) {
                fprintf(stderr, "complete: %s: no completion specification\n", cmd->argv[i]);
                rc = 1;
            }
        }
        return rc;
    }

    if (strcmp(cmd->argv[1], "-r") == 0) {
        if (cmd->argc == 2) {
            comp_unregister_all();
            return 0;
        }
        int rc = 0;
        for (int i = 2; i < cmd->argc; i++) {
            if (!comp_unregister(cmd->argv[i])) {
                fprintf(stderr, "complete: %s: no completion specification\n", cmd->argv[i]);
                rc = 1;
            }
        }
        return rc;
    }

    if (strcmp(cmd->argv[1], "-C") == 0 && cmd->argc >= 4) {
        const char *completer = cmd->argv[2];
        for (int i = 3; i < cmd->argc; i++) {
            comp_register(cmd->argv[i], completer);
        }
        return 0;
    }

    fprintf(stderr, "complete: usage: complete [-C command] [-p] [-r] [name ...]\n");
    return 1;
}

int run_builtin(const Command *cmd) {
    const char *name = cmd->argv[0];

    if (strcmp(name, "exit") == 0) {
        int code = (cmd->argc > 1) ? atoi(cmd->argv[1]) : 0;
        exit(code);
    }
    if (strcmp(name, "echo") == 0) {
        for (int i = 1; i < cmd->argc; i++) {
            if (i > 1) putchar(' ');
            fputs(cmd->argv[i], stdout);
        }
        putchar('\n');
        return 0;
    }
    if (strcmp(name, "pwd") == 0) {
        char cwd[PATH_MAX];
        if (getcwd(cwd, sizeof(cwd))) {
            printf("%s\n", cwd);
            return 0;
        }
        return 1;
    }
    if (strcmp(name, "cd") == 0) {
        return builtin_cd(cmd);
    }
    if (strcmp(name, "type") == 0) {
        return builtin_type(cmd);
    }
    if (strcmp(name, "complete") == 0) {
        return builtin_complete(cmd);
    }
    return 1;
}
