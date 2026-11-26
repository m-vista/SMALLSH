# Smallsh – Custom Unix Shell

This project was developed for an Operating Systems course at Oregon State University. Smallsh is a simplified Unix shell written in C that demonstrates process management, signal handling, and input/output redirection.

## Features

- Built-in commands: `cd`, `status`, and `exit`
- External command execution using `fork()` and `execvp()`
- Foreground and background process execution using `&`
- Input (`<`) and output (`>`) redirection
- Signal handling for Ctrl+C and Ctrl+Z
- Foreground-only mode
- Background process monitoring and cleanup on exit

## Build and Run

Requires a POSIX-compatible environment, such as Linux, and a C compiler.

```bash
gcc -std=gnu99 -o smallsh smallsh.c
./smallsh
```

## Example Commands

```text
: ls -l
: pwd
: echo hello > output.txt
: cat < output.txt
: sleep 10 &
: status
: exit
```

## Files

- `smallsh.c` – Shell implementation

## Technologies

C, Unix/POSIX system calls, process management, and signal handling.
