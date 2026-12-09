#include "shell.h"
#include <stdio.h>
#include <stdlib.h>

#include <stdio.h>

#include <sys/ioctl.h>
#include <unistd.h>
static void print_banner(void) {
    /* ANSI TrueColor & 256-color codes matching the OpenCode TUI palette */
    const char *RST       = "\033[0m";
    const char *GRAY_DARK = "\033[38;5;244m";       /* Muted gray for "KART" */
    const char *WHITE_BRT = "\033[1;38;5;255m";     /* Crisp white for "ANA" */

    struct winsize w;
    int term_width = (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0) ? w.ws_col : 80;
    int pad = (term_width > 45) ? (term_width - 45) / 2 : 0;

    puts("");
    printf("%*s%s█  █  ▄▀▀▄  █▀▀▄  ▀▀█▀▀%s  %s▄▀▀▄  █▄  █  ▄▀▀▄%s\n", pad, "", GRAY_DARK, RST, WHITE_BRT, RST);
    printf("%*s%s█▄▀   █▄▄█  █▄▄▀    █  %s  %s█▄▄█  █ ▀▄█  █▄▄█%s\n", pad, "", GRAY_DARK, RST, WHITE_BRT, RST);
    printf("%*s%s█ ▀▄  █  █  █  █    █  %s  %s█  █  █  ▀█  █  █%s\n", pad, "", GRAY_DARK, RST, WHITE_BRT, RST);
    printf("%*s%s▒  ▒  ▒  ▒  ▒  ▒    ▒  %s  %s▒  ▒  ▒   ▒  ▒  ▒%s\n", pad, "", GRAY_DARK, RST, WHITE_BRT, RST);
    puts("");

}


int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    char line[MAX_LINE];
    print_banner();
    while (1) {
        printf("$ ");
        int status = read_line_raw(line, sizeof(line));
        if (status < 0) {
            break; /* EOF */
        }

        Command cmd;
        if (!parse_command(line, &cmd)) {
            continue;
        }
        if (cmd.argc > 0) {
            execute_command(&cmd);
        }
        free_command(&cmd);
    }

    comp_unregister_all();
    return 0;
}
