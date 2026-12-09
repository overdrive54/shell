#include "shell.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static char *read_token(const char **p, bool *was_quoted) {
    const char *s = *p;
    while (*s && isspace((unsigned char)*s)) s++;
    if (!*s) {
        *p = s;
        return NULL;
    }

    size_t cap = 64, len = 0;
    char *buf = malloc(cap);
    bool in_single = false, in_double = false;
    *was_quoted = false;

    while (*s) {
        if (!in_single && !in_double && isspace((unsigned char)*s)) {
            break;
        }

        if (in_single) {
            if (*s == '\'') {
                in_single = false;
                s++;
                continue;
            }
            if (len + 1 >= cap) buf = realloc(buf, cap *= 2);
            buf[len++] = *s++;
        } else if (in_double) {
            if (*s == '"') {
                in_double = false;
                s++;
                continue;
            }
            if (*s == '\\' && s[1] != '\0') {
                char next = s[1];
                if (next == '"' || next == '\\' || next == '$' || next == '`' || next == '\n') {
                    s++;
                }
            }
            if (len + 1 >= cap) buf = realloc(buf, cap *= 2);
            buf[len++] = *s++;
        } else {
            if (*s == '\'') {
                in_single = true;
                *was_quoted = true;
                s++;
                continue;
            }
            if (*s == '"') {
                in_double = true;
                *was_quoted = true;
                s++;
                continue;
            }
            if (*s == '\\' && s[1] != '\0') {
                s++;
                if (len + 1 >= cap) buf = realloc(buf, cap *= 2);
                buf[len++] = *s++;
                continue;
            }
            if (len + 1 >= cap) buf = realloc(buf, cap *= 2);
            buf[len++] = *s++;
        }
    }

    buf[len] = '\0';
    *p = s;
    return buf;
}

bool parse_command(const char *line, Command *cmd) {
    memset(cmd, 0, sizeof(*cmd));
    const char *p = line;

    while (*p) {
        bool quoted = false;
        char *tok = read_token(&p, &quoted);
        if (!tok) break;

        if (!quoted && (strcmp(tok, ">") == 0 || strcmp(tok, "1>") == 0 ||
                        strcmp(tok, ">>") == 0 || strcmp(tok, "1>>") == 0 ||
                        strcmp(tok, "2>") == 0 || strcmp(tok, "2>>") == 0)) {
            bool is_err = (tok[0] == '2');
            bool is_app = (strstr(tok, ">>") != NULL);
            free(tok);

            bool target_quoted = false;
            char *target = read_token(&p, &target_quoted);
            if (!target) {
                free_command(cmd);
                return false;
            }
            if (is_err) {
                free(cmd->stderr_file);
                cmd->stderr_file = target;
                cmd->stderr_append = is_app;
            } else {
                free(cmd->stdout_file);
                cmd->stdout_file = target;
                cmd->stdout_append = is_app;
            }
            continue;
        }

        if (cmd->argc < MAX_ARGS - 1) {
            cmd->argv[cmd->argc++] = tok;
        } else {
            free(tok);
        }
    }

    cmd->argv[cmd->argc] = NULL;
    return true;
}

void free_command(Command *cmd) {
    for (int i = 0; i < cmd->argc; i++) {
        free(cmd->argv[i]);
    }
    free(cmd->stdout_file);
    free(cmd->stderr_file);
    memset(cmd, 0, sizeof(*cmd));
}
