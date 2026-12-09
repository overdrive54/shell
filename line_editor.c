#include "shell.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static struct termios orig_termios;
static bool raw_enabled = false;

static void disable_raw_mode(void) {
    if (raw_enabled) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
        raw_enabled = false;
    }
}

static void enable_raw_mode(void) {
    if (!isatty(STDIN_FILENO)) return;
    tcgetattr(STDIN_FILENO, &orig_termios);
    struct termios raw = orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    raw_enabled = true;
}

static void replace_token(char *buf, size_t *len, size_t size,
                          size_t token_start, const char *replacement, bool add_space) {
    size_t cur_len = *len - token_start;
    for (size_t i = 0; i < cur_len; i++) {
        fputs("\b \b", stdout);
    }

    size_t rlen = strlen(replacement);
    if (token_start + rlen + 2 >= size) return;

    memcpy(buf + token_start, replacement, rlen);
    *len = token_start + rlen;
    fputs(replacement, stdout);

    if (add_space) {
        buf[(*len)++] = ' ';
        putchar(' ');
    }
    buf[*len] = '\0';
}

int read_line_raw(char *buf, size_t size) {
    if (!isatty(STDIN_FILENO)) {
        if (!fgets(buf, (int)size, stdin)) return -1;
        size_t l = strlen(buf);
        while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = '\0';
        return (int)l;
    }

    enable_raw_mode();
    size_t len = 0;
    buf[0] = '\0';
    int tab_count = 0;

    while (1) {
        char c;
        ssize_t n = read(STDIN_FILENO, &c, 1);
        if (n <= 0) {
            disable_raw_mode();
            return -1;
        }

        if (c == '\r' || c == '\n') {
            putchar('\n');
            buf[len] = '\0';
            disable_raw_mode();
            return (int)len;
        }

        if (c == 4) { /* Ctrl-D */
            if (len == 0) {
                disable_raw_mode();
                return -1;
            }
            continue;
        }

        if (c == 127 || c == '\b') {
            tab_count = 0;
            if (len > 0) {
                len--;
                buf[len] = '\0';
                fputs("\b \b", stdout);
            }
            continue;
        }

        if (c == '\t') {
            buf[len] = '\0';
            size_t token_start = 0;
            StrList cands;
            comp_get_candidates(buf, len, &token_start, &cands);

            if (cands.count == 0) {
                putchar('\x07');
                tab_count = 0;
            } else if (cands.count == 1) {
                const char *m = cands.items[0];
                size_t mlen = strlen(m);
                bool is_dir = (mlen > 0 && m[mlen - 1] == '/');
                replace_token(buf, &len, size, token_start, m, !is_dir);
                tab_count = 0;
            } else {
                char *lcp = longest_common_prefix(&cands);
                size_t cur_len = len - token_start;
                if (strlen(lcp) > cur_len) {
                    replace_token(buf, &len, size, token_start, lcp, false);
                    tab_count = 0;
                } else if (tab_count == 0) {
                    putchar('\x07');
                    tab_count = 1;
                } else {
                    putchar('\n');
                    for (size_t i = 0; i < cands.count; i++) {
                        if (i > 0) fputs("  ", stdout);
                        fputs(cands.items[i], stdout);
                    }
                    printf("\n$ %s", buf);
                    tab_count = 0;
                }
                free(lcp);
            }

            strlist_free(&cands);
            continue;
        }

        if (c >= 32 && c < 127) {
            tab_count = 0;
            if (len + 1 < size) {
                buf[len++] = c;
                buf[len] = '\0';
                putchar(c);
            }
        }
    }
}
