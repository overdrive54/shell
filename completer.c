#include "shell.h"
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    char *cmd;
    char *completer;
} CompSpec;

static CompSpec *specs = NULL;
static size_t spec_count = 0;

/* --- StrList helpers --- */
static void strlist_push(StrList *list, const char *s) {
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 16;
        list->items = realloc(list->items, list->cap * sizeof(char *));
    }
    list->items[list->count++] = strdup(s);
}

static int cmp_str(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void strlist_sort_unique(StrList *list) {
    if (list->count <= 1) return;
    qsort(list->items, list->count, sizeof(char *), cmp_str);
    size_t w = 1;
    for (size_t r = 1; r < list->count; r++) {
        if (strcmp(list->items[r], list->items[w - 1]) != 0) {
            list->items[w++] = list->items[r];
        } else {
            free(list->items[r]);
        }
    }
    list->count = w;
}

void strlist_free(StrList *list) {
    for (size_t i = 0; i < list->count; i++) free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}

char *longest_common_prefix(const StrList *list) {
    if (list->count == 0) return strdup("");
    size_t prefix_len = strlen(list->items[0]);
    for (size_t i = 1; i < list->count; i++) {
        size_t j = 0;
        while (j < prefix_len && list->items[i][j] == list->items[0][j]) j++;
        prefix_len = j;
    }
    char *res = malloc(prefix_len + 1);
    memcpy(res, list->items[0], prefix_len);
    res[prefix_len] = '\0';
    return res;
}

/* --- Programmable Completion Registry --- */
static int find_spec(const char *cmd) {
    for (size_t i = 0; i < spec_count; i++) {
        if (strcmp(specs[i].cmd, cmd) == 0) return (int)i;
    }
    return -1;
}

void comp_register(const char *cmd, const char *completer) {
    int idx = find_spec(cmd);
    if (idx >= 0) {
        free(specs[idx].completer);
        specs[idx].completer = strdup(completer);
        return;
    }
    specs = realloc(specs, (spec_count + 1) * sizeof(CompSpec));
    specs[spec_count].cmd = strdup(cmd);
    specs[spec_count].completer = strdup(completer);
    spec_count++;
}

bool comp_unregister(const char *cmd) {
    int idx = find_spec(cmd);
    if (idx < 0) return false;
    free(specs[idx].cmd);
    free(specs[idx].completer);
    memmove(&specs[idx], &specs[idx + 1], (spec_count - idx - 1) * sizeof(CompSpec));
    spec_count--;
    return true;
}

void comp_unregister_all(void) {
    for (size_t i = 0; i < spec_count; i++) {
        free(specs[i].cmd);
        free(specs[i].completer);
    }
    free(specs);
    specs = NULL;
    spec_count = 0;
}

bool comp_print(const char *cmd) {
    if (cmd) {
        int idx = find_spec(cmd);
        if (idx < 0) return false;
        printf("complete -C %s %s\n", specs[idx].completer, specs[idx].cmd);
        return true;
    }
    for (size_t i = 0; i < spec_count; i++) {
        printf("complete -C %s %s\n", specs[i].completer, specs[i].cmd);
    }
    return true;
}

/* --- Candidate Generators --- */
static void collect_command_candidates(const char *prefix, StrList *out) {
    static const char *builtins[] = {"echo", "exit", "type", "pwd", "cd", "complete", NULL};
    size_t plen = strlen(prefix);

    for (int i = 0; builtins[i]; i++) {
        if (strncmp(builtins[i], prefix, plen) == 0) {
            strlist_push(out, builtins[i]);
        }
    }

    const char *path_env = getenv("PATH");
    if (!path_env) return;

    char *copy = strdup(path_env);
    char *saveptr = NULL;
    char *dir_path = strtok_r(copy, ":", &saveptr);
    while (dir_path) {
        DIR *d = opendir(dir_path);
        if (d) {
            struct dirent *ent;
            while ((ent = readdir(d)) != NULL) {
                if (strncmp(ent->d_name, prefix, plen) != 0) continue;
                char full[PATH_MAX];
                snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
                struct stat st;
                if (stat(full, &st) == 0 && !S_ISDIR(st.st_mode) && access(full, X_OK) == 0) {
                    strlist_push(out, ent->d_name);
                }
            }
            closedir(d);
        }
        dir_path = strtok_r(NULL, ":", &saveptr);
    }
    free(copy);
}

static void collect_file_candidates(const char *cur, StrList *out) {
    const char *slash = strrchr(cur, '/');
    char dir_part[PATH_MAX];
    const char *base_prefix;

    if (slash) {
        size_t dlen = (size_t)(slash - cur + 1);
        memcpy(dir_part, cur, dlen);
        dir_part[dlen] = '\0';
        base_prefix = slash + 1;
    } else {
        dir_part[0] = '\0';
        base_prefix = cur;
    }

    const char *open_dir = dir_part[0] ? dir_part : ".";
    DIR *d = opendir(open_dir);
    if (!d) return;

    size_t blen = strlen(base_prefix);
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        if (ent->d_name[0] == '.' && base_prefix[0] != '.') continue;
        if (strncmp(ent->d_name, base_prefix, blen) != 0) continue;

        char full[PATH_MAX];
        snprintf(full, sizeof(full), "%s%s", dir_part, ent->d_name);

        struct stat st;
        if (stat(full, &st) == 0 && S_ISDIR(st.st_mode)) {
            char dir_cand[PATH_MAX];
            snprintf(dir_cand, sizeof(dir_cand), "%s/", full);
            strlist_push(out, dir_cand);
        } else {
            strlist_push(out, full);
        }
    }
    closedir(d);
}

static void collect_programmable_candidates(const char *completer, const char *cmd,
                                            const char *cur, const char *prev,
                                            const char *line, size_t point,
                                            StrList *out) {
    char *exec_path = find_in_path(completer);
    if (!exec_path) return;

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        free(exec_path);
        return;
    }

    pid_t pid = fork();
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);

        char point_buf[32];
        snprintf(point_buf, sizeof(point_buf), "%zu", point);
        setenv("COMP_LINE", line, 1);
        setenv("COMP_POINT", point_buf, 1);

        char *argv[] = {(char *)completer, (char *)cmd, (char *)cur, (char *)prev, NULL};
        execv(exec_path, argv);
        _exit(127);
    }

    close(pipefd[1]);
    FILE *fp = fdopen(pipefd[0], "r");
    if (fp) {
        char buf[MAX_LINE];
        size_t clen = strlen(cur);
        while (fgets(buf, sizeof(buf), fp)) {
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = '\0';
            if (l > 0 && strncmp(buf, cur, clen) == 0) {
                strlist_push(out, buf);
            }
        }
        fclose(fp);
    }
    waitpid(pid, NULL, 0);
    free(exec_path);
}

void comp_get_candidates(const char *line, size_t len, size_t *token_start, StrList *out) {
    memset(out, 0, sizeof(*out));

    /* Find start of current token */
    size_t start = len;
    while (start > 0 && !isspace((unsigned char)line[start - 1])) start--;
    *token_start = start;

    /* Extract tokens before current token */
    char cmd_name[MAX_LINE] = {0};
    char prev_word[MAX_LINE] = {0};
    bool is_first_token = true;

    size_t i = 0;
    while (i < start) {
        while (i < start && isspace((unsigned char)line[i])) i++;
        if (i >= start) break;
        size_t wstart = i;
        while (i < start && !isspace((unsigned char)line[i])) i++;
        size_t wlen = i - wstart;
        if (is_first_token) {
            memcpy(cmd_name, line + wstart, wlen);
            cmd_name[wlen] = '\0';
            memcpy(prev_word, cmd_name, wlen + 1);
            is_first_token = false;
        } else {
            memcpy(prev_word, line + wstart, wlen);
            prev_word[wlen] = '\0';
        }
    }

    char cur[MAX_LINE];
    size_t clen = len - start;
    memcpy(cur, line + start, clen);
    cur[clen] = '\0';

    if (is_first_token) {
        collect_command_candidates(cur, out);
    } else {
        int idx = find_spec(cmd_name);
        if (idx >= 0) {
            collect_programmable_candidates(specs[idx].completer, cmd_name,
                                            cur, prev_word, line, len, out);
        } else {
            collect_file_candidates(cur, out);
        }
    }

    strlist_sort_unique(out);
}
