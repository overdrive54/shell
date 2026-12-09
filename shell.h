#ifndef SHELL_H
#define SHELL_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_LINE 4096
#define MAX_ARGS 256

typedef struct {
    char *argv[MAX_ARGS];
    int argc;
    char *stdout_file;
    bool stdout_append;
    char *stderr_file;
    bool stderr_append;
} Command;

typedef struct {
    char **items;
    size_t count;
    size_t cap;
} StrList;

/* parser.c */
bool parse_command(const char *line, Command *cmd);
void free_command(Command *cmd);

/* builtins.c */
bool is_builtin(const char *name);
int run_builtin(const Command *cmd);

/* executor.c */
char *find_in_path(const char *cmd);
int execute_command(const Command *cmd);

/* completer.c */
void comp_register(const char *cmd, const char *completer);
bool comp_unregister(const char *cmd);
void comp_unregister_all(void);
bool comp_print(const char *cmd); /* cmd == NULL prints all */
void comp_get_candidates(const char *line, size_t len,
                         size_t *token_start, StrList *out);
char *longest_common_prefix(const StrList *list);
void strlist_free(StrList *list);

/* line_editor.c */
int read_line_raw(char *buf, size_t size);

#endif
