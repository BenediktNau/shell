// Benedikt Nau
// MatNR: 1472008
// Das ganze hier ist eine kleine Shell in C, welche Programme ausführen kann, eine Pipe implementiert hat, und ansonsten eigentlich nichts besonderes ist!

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include <sys/wait.h>

#define MAX_CMD_LEN 1024
#define MAX_ARGS 64

sig_atomic_t last_status = 0;

void handle_sighup(int sig)
{
    printf("\nSIGHUP empfangen. Poggers letzter Rückgabewert: %d\n", WEXITSTATUS(last_status));
    fflush(stdout);
}

// Unterfunktion für das ausführen von Programmen innerhalb einer Pipe
void parse_command(char *cmd, char **args)
{
    int i = 0;
    char *token = strtok(cmd, " ");
    while (token != NULL && i < MAX_ARGS - 1)
    {
        args[i++] = token;
        token = strtok(NULL, " ");
    }
    args[i] = NULL;
}

// Pipe Handeling
void handle_pipe(char *left_cmd, char *right_cmd)
{
    int pipearr[2];
    pid_t pid1, pid2;

    if (pipe(pipearr) == -1)
    {
        perror("pipe");
        return;
    }

    // 1. Programm:
    if ((pid1 = fork()) == 0)
    {

        dup2(pipearr[1], STDOUT_FILENO);
        close(pipearr[0]);
        close(pipearr[1]);

        char *args[MAX_ARGS];
        parse_command(left_cmd, args);
        execvp(args[0], args);

        // Error erkenne links:
        perror("execvp (pipe-left)");
        exit(EXIT_FAILURE);
    }

    // 2. Programm:
    if ((pid2 = fork()) == 0)
    {
        dup2(pipearr[0], STDIN_FILENO); // jeweils ausgabe wird in Pipe geschrieben
        close(pipearr[1]);
        close(pipearr[0]);

        char *args[MAX_ARGS];

        parse_command(right_cmd, args);
        execvp(args[0], args);

        // Error erkenne rechts:
        perror("execvp (pipe-right)");
        exit(EXIT_FAILURE);
    }

    close(pipearr[0]);
    close(pipearr[1]);
    waitpid(pid1, NULL, 0);
    waitpid(pid2, &last_status, 0);
}

void print_prompt()
{
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) != NULL)
    {
        printf("%s> ", cwd);
    }
    else
    {
        perror("getcwd");
    }
}

int main()
{

    int status;
    char cmdline[MAX_CMD_LEN];
    signal(SIGHUP, handle_sighup);

    while (1)
    {
        print_prompt();

        if (fgets(cmdline, MAX_CMD_LEN, stdin) == NULL)
        {
            break; // EOF (z.B. Ctrl+D)
        }

        // Zeilenumbruch entfernen
        cmdline[strcspn(cmdline, "\n")] = '\0';

        // Leere Eingabe ignorieren
        if (strlen(cmdline) == 0)
            continue;

        char *saveptr;
        char *command = strtok_r(cmdline, ";", &saveptr);

        while (command != NULL)
        {
            // Unterscheide Pipes und Mehere Commands:
            char *pipe = strchr(command, '|');
            if (pipe != NULL)
            {
                // PIPE detected → trenne in zwei Kommandos
                *pipe = '\0'; // Trenne ersten Teil vom zweiten
                char *left_cmd = command;
                char *right_cmd = pipe + 1;

                // Leerzeichen am Anfang entfernen
                while (*right_cmd == ' ')
                    right_cmd++;

                // Pipe verarbeiten (siehe unten)
                handle_pipe(left_cmd, right_cmd);
                command = strtok_r(NULL, ";", &saveptr);
                continue;
            }

            while (*command == ' ')
                command++;

            printf(" \n");
            // Kommando in Argumente splitten
            char *args[MAX_ARGS];
            int i = 0;

            // splittet cmdline string auf
            char command_copy[MAX_CMD_LEN];
            strncpy(command_copy, command, MAX_CMD_LEN); // Copy von command list, weil comandliste wird zerschossen
            command_copy[MAX_CMD_LEN - 1] = '\0';

            args[i] = strtok(command_copy, " ");

            // speichert ARray in args
            while (args[i] != NULL && i < MAX_ARGS - 1)
            {
                args[++i] = strtok(NULL, " ");
            }

            args[i] = NULL; // beendet Array mit NULL

            if (args[0] == NULL)
            {
                command = strtok_r(NULL, ";", &saveptr);
                continue;
            }

            if (strcmp(args[0], "exit") == 0)
            {
                exit(0);
            }

            if (strcmp(args[0], "ret") == 0)
            {
                printf("Return Value of last called program was: %d  \n", status);
                command = strtok_r(NULL, ";", &saveptr);
                continue;
            }

            // Problem behandlung falls ich das Directory wechseln möchte!!!! Sonst Aufruf externes Programm --> keine Funktion Intern der Shell
            if (strcmp(args[0], "cd") == 0)
            {
                const char *target = args[1] ? args[1] : getenv("HOME");
                if (chdir(target) != 0) // führt chDir aus --> wenn exit code ungleich 0 dann error
                {
                    perror("cd");
                }
                command = strtok_r(NULL, ";", &saveptr);
                continue;
            }

            // Kindprozess erzeugen
            pid_t pid = fork();
            if (pid == 0)
            {
                // Kommando ausführen:
                // Neue Prozess wird Erzeugt jeweils mit dem mit gegebenen Programm durch execvp
                execvp(args[0], args);

                perror("pogchamp");
                exit(EXIT_FAILURE);
            }
            else if (pid > 0)
            {
                // Elternprozess: Warten
                waitpid(pid, &status, 0);
            }
            else
            {
                perror("child");
            }

            command = strtok_r(NULL, ";", &saveptr);
        }
    }

    return 0;
}
