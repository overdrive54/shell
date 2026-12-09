# KARTANA

```text
  ██╗  ██╗ █████╗ ██████╗ ████████╗ █████╗ ███╗   ██╗ █████╗ 
  ██║ ██╔╝██╔══██╗██╔══██╗╚══██╔══╝██╔══██╗████╗  ██║██╔══██╗
  █████╔╝ ███████║██████╔╝   ██║   ███████║██╔██╗ ██║███████║
  ██╔═██╗ ██╔══██║██╔══██╗   ██║   ██╔══██║██║╚██╗██║██╔══██║
  ██║  ██╗██║  ██║██║  ██║   ██║   ██║  ██║██║ ╚████║██║  ██║
  ╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝   ╚═╝   ╚═╝  ╚═╝╚═╝  ╚═══╝╚═╝  ╚═╝
```

A lightweight, POSIX-compliant interactive Unix shell written from scratch in **C11** for Linux, featuring a zero-dependency raw `termios` line editor, shell quoting/escaping, stream redirections, filename/executable tab completion, and Bash-style programmable completion (`complete`).

---

## Features

### Core REPL & Execution
* **Interactive REPL:** Custom `$ ` prompt loop with clean EOF (`Ctrl+D`) and `exit` handling.
* **Built-in Commands:**
  * `echo` — Print arguments separated by spaces.
  * `exit [code]` — Terminate the shell with an optional exit status.
  * `type <cmd>` — Identify whether a command is a shell builtin or resolve its executable path via `$PATH`.
  * `pwd` — Print the current working directory.
  * `cd [dir]` — Change directories using absolute paths, relative paths, or `~` (`$HOME`) expansion.
  * `complete` — Register, inspect, and remove custom command completion specifications.
* **External Program Execution:** Resolves executables across `$PATH` directories (verifying file existence and `X_OK` permissions) and spawns child processes via `fork()` and `execv()`.

### Quoting & Escaping
* **Single Quotes (`'...'`):** Preserves all characters literally, including spaces, double quotes, and backslashes.
* **Double Quotes (`"..."`):** Preserves whitespace while supporting backslash escaping for `"`, `\`, `$`, `` ` ``, and newlines.
* **Backslash Escaping (`\`):** Escapes special characters and whitespace outside quotes.
* **Quoted Executables:** Supports invoking executables whose names or paths contain spaces or special characters.

### I/O Redirection
* **Stdout Redirection:** `>` and `1>` (truncate/create), `>>` and `1>>` (append).
* **Stderr Redirection:** `2>` (truncate/create), `2>>` (append).
* Safely duplicates and restores file descriptors (`dup` / `dup2`) across both built-in commands and forked child processes.

### Raw Terminal Line Editor & Tab Completion
Built directly on POSIX `termios` (unbuffered raw mode without `readline` or external libraries):
* **Command Completion:** Completes shell builtins and executable files found in `$PATH`.
* **Filename & Path Completion:** Completes files, nested paths (e.g., `src/sh<Tab>`), and directories (automatically appending `/`).
* **Smart Ambiguity Handling:**
  * Completes up to the **longest common prefix** across multiple matches.
  * Emits the terminal bell (`\x07`) on the first ambiguous `Tab` and lists all sorted candidates on double-`Tab`.
* **Programmable Completion (`complete`):**
  * `complete -C <completer> <cmd>` — Register an external completer executable for `<cmd>`.
  * `complete -p [cmd ...]` — Display registered completion specifications.
  * `complete -r [cmd ...]` — Unregister specific or all completion specifications.
  * Exports `COMP_LINE` and `COMP_POINT` environment variables and passes `cmd`, `cur`, and `prev` arguments to the completer script/binary.

---

## Project Architecture

```text
kartana/
├── Makefile              # Build configuration (-std=c11 -Wall -Wextra)
└── src/
    ├── shell.h           # Shared data structures, constants, and module prototypes
    ├── main.c            # Entry point, startup banner, and main REPL loop
    ├── parser.c          # Tokenizer for quotes, backslashes, and redirection operators
    ├── builtins.c        # Implementations of echo, exit, type, pwd, cd, and complete
    ├── executor.c        # $PATH lookup, file descriptor redirection, and fork/execv
    ├── completer.c       # Builtin, $PATH, filesystem, and programmable (-C) candidate engine
    └── line_editor.c     # Raw termios keyboard handling, backspace, and Tab / double-Tab UI
```

---

## Getting Started

### Prerequisites
* **OS:** Linux (or any POSIX-compliant environment with `<termios.h>`)
* **Compiler:** `gcc` or `clang` supporting C11
* **Build Tool:** `make`

### Build & Run

```bash
# Clone the repository
git clone https://github.com/<your-username>/kartana.git
cd kartana

# Compile the shell
make

# Launch kartana
./my_shell
```

To clean build artifacts:

```bash
make clean
```

---

## Usage Examples

### Navigation & Builtins
```sh
$ type echo
echo is a shell builtin
$ type grep
grep is /usr/bin/grep
$ pwd
/home/user/kartana
$ cd src
$ pwd
/home/user/kartana/src
$ cd ~
```

### Quoting & Escaping
```sh
$ echo 'single\nquotes' "double\"quotes\\ok" escaped\ space
single\nquotes double"quotes\ok escaped space
```

### Stdout & Stderr Redirection
```sh
$ echo "kartana log start" > /tmp/k.out
$ echo "appended line" >> /tmp/k.out
$ cat /tmp/k.out
kartana log start
appended line

$ ls /nonexistent 2> /tmp/k.err
$ cat /tmp/k.err
ls: cannot access '/nonexistent': No such file or directory
```

### Programmable Tab Completion
Create an executable completion script:
```sh
printf '#!/bin/sh\nprintf "deploy\ndebug\ndiagnostics\ndocs\n"\n' > /tmp/demo_comp.sh
chmod +x /tmp/demo_comp.sh
```

Register and use it inside `kartana`:
```sh
$ complete -C /tmp/demo_comp.sh kartana
$ complete -p
complete -C /tmp/demo_comp.sh kartana
$ kartana d<Tab><Tab>
debug  deploy  diagnostics  docs
$ kartana dep<Tab>
$ kartana deploy
$ complete -r kartana
```

---

## Roadmap

* [ ] Pipelines (`cmd1 | cmd2 | ...`)
* [ ] Persistent command history (`history` builtin + `Up`/`Down` arrow navigation)
* [ ] In-line cursor navigation (`Left`/`Right` arrows, `Home`/`End`)
* [ ] Signal handling (`SIGINT` / `Ctrl+C` forwarding to foreground child processes)

---

## License

This project is open-source and available under the [MIT License](LICENSE).
