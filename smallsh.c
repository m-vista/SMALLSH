/*
    Assignment 4: SMALLSH
    Author: Mohana Vista
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_LINE 2048
#define MAX_ARGS 512
#define MAX_BACKGROUND 2048

// Global flags. 0 is false, 1 is true
volatile sig_atomic_t foreground_mode = 0;
volatile sig_atomic_t reading_input = 0;

/*
    Function: handle_sigtstp
    Switched between normal and foreground-only mode when SIGTSTP is received
    Arguments:
        signal_number: Signal number provided when the handler is called. 
    Variables:
        message: Mode change message
*/
void handle_sigtstp(int signal_number) {

    if (foreground_mode == 0) {
        char message[] = "\nEntering foreground-only mode (& is now ignored)\n";
        foreground_mode = 1;
        write(STDOUT_FILENO, message, sizeof(message) - 1);
    } else {
        char message[] = "\nExiting foreground-only mode\n";
        foreground_mode = 0;
        write(STDOUT_FILENO, message, sizeof(message) - 1);
    }

    // Show prompt again if waiting for input
    if (reading_input == 1) {
        write(STDOUT_FILENO, ": ", 2);
    }
}

/*
    Function: print_status
    Prints the exit value or terminating signal from a child process result
    Arguments: 
        Statuts: Encoded termination status returned at waitpid
*/
void print_status(int status) {
    if (WIFEXITED(status)) {
        printf("exit value %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("terminated by signal %d\n", WTERMSIG(status));
    }
    fflush(stdout);
}

/*
    Function: check_background
    Checks background processes and prints a message for each completed child
    Arguments:
        children: List of unfinished background process IDs
        count: Pointer to the number of process IDs stored in the array    
    Variables:
        i: Current array position
        status: Child termination status
        result: Return value form teh nonblocking waitpid call
*/
void check_background(pid_t children[], int *count) {
    int i = 0;
    int status;

    while (i < *count) {

        // WNOHANG checking for completion
        pid_t result = waitpid(children[i], &status, WNOHANG);

        if (result > 0) {
            printf("background pid %ld is done: ", (long)result);
            fflush(stdout);
            print_status(status);

            // Removing this PID and checking the replacement entry nest
            children[i] = children[*count - 1];
            *count = *count -1;
        } else {
            i++;
        }
    }
}

/*
    Function: redirect_file
    Opens a file and redirects the child's input/output
    Arguments:
        filename: Name of the file to open
        target: Standard input (0) or standard output (1)
    Variables:
        fd: File descriptor returned by open
*/
void redirect_file(char *filename, int target) {
    int fd;

    if (target == STDIN_FILENO) {
        fd = open(filename, O_RDONLY);
    } else {
        fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    }

    // Can't open file
    if (fd == -1) {
        if (target == STDIN_FILENO) {
            fprintf(stderr, "cannot open %s for input\n", filename);
        } else {
            fprintf(stderr, "cannot open %s for output\n", filename);
        }
        fflush(stderr);
        exit(1);
    }

    // Replace with opened file
    dup2(fd, target);
    close(fd);
}

/*
    main
    Reads commands, handles built ins and starts foreground/background children
    Variables:
        input: Command line read from standard input
        words: All words in the command line
        args: Command name and arguments passed
        children, child_count: Background process IDs and their count
        last_status: Result of the last foreground command
        ignore, stop_action: Signal handling settings for the shell
        stop_set, previous_set: Signal sets used to delay SIGTSTP handling
*/
int main(void) {

    // Variables
    char input[MAX_LINE + 2];
    char *words[MAX_LINE];
    char *args[MAX_ARGS + 2];
    pid_t children[MAX_BACKGROUND];
    int child_count = 0;
    int last_status = 0;
    struct sigaction ignore = {0};
    struct sigaction stop_action = {0};
    sigset_t stop_set;
    sigset_t previous_set;

    // Ignore SIGINT in the parent shell
    ignore.sa_handler = SIG_IGN;
    sigemptyset(&ignore.sa_mask);
    sigaction(SIGINT, &ignore, NULL);

    // Handle SIGTSTP and restart
    stop_action.sa_handler = handle_sigtstp;
    sigfillset(&stop_action.sa_mask);

    stop_action.sa_flags = SA_RESTART;
    sigaction(SIGTSTP, &stop_action, NULL);

    // signal set to delay CTRL-Z
    sigemptyset(&stop_set);
    sigaddset(&stop_set, SIGTSTP);

    while (1) {
        int word_count = 0;
        int arg_count = 0;
        int background = 0;
        char *input_file = NULL;
        char *output_file = NULL;
        char *token;
        char *next_word;
        pid_t child;

        // check backgroup childern and display next prompt
        check_background(children, &child_count);
        printf(": ");
        fflush(stdout);
        reading_input = 1;
        if (fgets(input, sizeof(input), stdin) == NULL) {
            reading_input = 0;
            break;
        }
        reading_input = 0;

        // Split input into words ignoring blank lines and comments
        token = strtok_r(input, " \t\n", &next_word);
        if (token == NULL || token[0] == '#') {
            continue;
        }
        while (token != NULL) {
            words[word_count] = token;
            word_count++;
            token = strtok_r(NULL, " \t\n", &next_word);
        }

        // "&" at the end requests background execution
        if (strcmp(words[word_count - 1], "&") == 0) {
            background = 1;
            word_count--;
        }

        // store redirection filenames and command arguments
        for (int i = 0; i < word_count; i++) {
            if (strcmp(words[i], "<") == 0) {
                i++;
                input_file = words[i];
            } else if (strcmp(words[i], ">") == 0) {
                i++;
                output_file = words[i];
            } else {
                args[arg_count] = words[i];
                arg_count++;
            }
        }
        args[arg_count] = NULL;

        // Built in commands

        // exit
        if (strcmp(args[0], "exit") == 0) {
            break;
        }

        // cd
        if (strcmp(args[0], "cd") == 0) {
            // default to HOME
            char *directory = args[1];
            if (directory == NULL) {
                directory = getenv("HOME");
            }
            if (chdir(directory) == -1) {
                perror("cd");
            }
            continue;
        }

        // status
        if (strcmp(args[0], "status") == 0) {
            print_status(last_status);
            continue;
        }

        // wait for foreground to finish
        sigprocmask(SIG_BLOCK, &stop_set, &previous_set);
        if (foreground_mode == 1) {
            background = 0;
        }

        // Create a child for external commands
        child = fork();
        if (child == -1) {
            perror("fork");
        } else if (child == 0) {
            // Background children ignore SIGINT; foreground children use default
            struct sigaction interrupt_action = {0};
            if (background == 1) {
                interrupt_action.sa_handler = SIG_IGN;
            } else {
                interrupt_action.sa_handler = SIG_DFL;
            }   
            sigemptyset(&interrupt_action.sa_mask);
            sigaction(SIGINT, &interrupt_action, NULL);
            sigaction(SIGTSTP, &ignore, NULL);
            sigprocmask(SIG_SETMASK, &previous_set, NULL);

            // Input/output redirection
            if (input_file != NULL) {
                redirect_file(input_file, STDIN_FILENO);
            } else if (background) {
                redirect_file("/dev/null", STDIN_FILENO);
            }
            if (output_file != NULL) {
                redirect_file(output_file, STDOUT_FILENO);
            } else if (background) {
                redirect_file("/dev/null", STDOUT_FILENO);
            }

            // Search PATh and replace this child with requested program
            execvp(args[0], args);
            perror(args[0]);
            exit(1);
        } else if (background) {
            // Save the background PID
            children[child_count] = child;
            child_count++;
            printf("background pid is %ld\n", (long)child);
            fflush(stdout);
        } else {
            // Wait for foreground command and save its termination status
            waitpid(child, &last_status, 0);
            if (WIFSIGNALED(last_status)) {
                print_status(last_status);
            }
        }

        // pending SIGTSTP after foreground command is finished
        sigprocmask(SIG_SETMASK, &previous_set, NULL);
    }

    // kill remaining background children before exiting
    for (int i = 0; i < child_count; i++) {
        kill(children[i], SIGKILL);
    }
    // collect terminated children
    for (int i = 0; i < child_count; i++) {
        waitpid(children[i], NULL, 0);
    }
    return 0;
}