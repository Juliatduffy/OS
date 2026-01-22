#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <assert.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <errno.h>

#define SH_TOK_BUFSIZE 64
#define SH_TOK_DELIM " \t\r\n\a"

void sh_loop(void);
char* sh_read_line(void);
char** sh_split_line(char*);
int sh_execute(char**);
int sh_launch(char **args);
int contains_string(char **args, char* s);

int main(int argc, char **argv)
{
  sh_loop();
  return EXIT_SUCCESS;
}

/*
This function runs in a loop, and it provides a prompt to the user every time the loop executes

Once the user enters a command, 
- it calls sh_read_line to read the command
- sh_split_line to parse it
- and finally sh_execute to execute the command. 

It then loops back, trying to do the same thing all over again. Note here that the termination 
of the loop is dependant on the status variable, which you will have to set appropriately when 
you write the sh_execute function.
*/
void sh_loop(void)
{
  char *line;
  char **args;
  int status;

  do {
    printf("utsh$ ");
    line = sh_read_line();
    args = sh_split_line(line);
    status = sh_execute(args);

    free(line);
    free(args);
  } while (status);
}

/*
Use getline to get one line of user input, with spaces. 
EOF exits the shell. An EOF can be sent using CTRL_D.
*/
char *sh_read_line(void)
{
  char *line = NULL;
  size_t bufsize = 0;  // have getline allocate a buffer for us

  if (getline(&line, &bufsize, stdin) == -1) {
    if (feof(stdin))  // EOF
    {
      fprintf(stderr, "EOF\n");
      exit(EXIT_SUCCESS);
    } else {
      fprintf(stderr, "Value of errno: %d\n", errno);
      exit(EXIT_FAILURE);
    }
  }
  return line;
}

/*
Splits the input string into tokens, using whitespace as the delimiter.
A null terminator '\0' is placed at the end of each token.
*/
char **sh_split_line(char *line)
{
  int bufsize = SH_TOK_BUFSIZE;
  int position = 0;
  char **tokens = malloc(bufsize * sizeof(char *));
  char *token, **tokens_backup;

  if (!tokens) {
    fprintf(stderr, "sh: allocation error\n");
    exit(EXIT_FAILURE);
  }

  token = strtok(line, SH_TOK_DELIM);
  while (token != NULL) {
    tokens[position] = token;
    position++;

    if (position >= bufsize) {
      bufsize += SH_TOK_BUFSIZE;
      tokens_backup = tokens;
      tokens = realloc(tokens, bufsize * sizeof(char *));
      if (!tokens) {
        free(tokens_backup);
        fprintf(stderr, "sh: allocation error\n");
        exit(EXIT_FAILURE);
      }
    }

    token = strtok(NULL, SH_TOK_DELIM);
  }
  tokens[position] = NULL;
  return tokens;
}

int sh_execute(char **args)
{
  if (args[0] == NULL) {
    return 1;  // An empty command was entered.
  }

  int redirect_in = contains_string(args, "<");
  int redirect_out = contains_string(args, ">");

  if(redirect_in >= 0){
    close(0);
    open(args[redirect_out - 1], O_RDONLY);
  }
  if(redirect_out >= 0){
    close(1);
    open(args[redirect_out + 1], O_WRONLY);
  }

  return sh_launch(args);   // launch
}

// debug life
void print_stuff(char **args){
  printf("args: \n");
  // arguments
  for (int i = 0; args[i] != NULL; i++) {
        printf("arg %d: %s\n", i, args[i]);
  }
}


/*
Your shell must:
- Use the UNIX process interface: fork(), exec*() 
  (preferably a PATH-searching variant such as execvp), wait() or waitpid()
- Handle execution failures by printing an error message.
- Return an appropriate value, so the shell loop continues correctly.
- Execute programs using absolute paths (e.g., /bin/ls)
- Execute programs using PATH lookup (e.g., ls)
- Pass arguments correctly to the executed program
*/
int sh_launch(char **args){
  int p[2];
  pipe(p);

  print_stuff(args);

  int pid = fork();
  //error
  if (pid < 0){
    printf("Error creating child process!\n");
  }
  // child
  else if(pid == 0){
    execvp(args[0], args); // we assume program is first arg here
    printf("Not a program dumbass!\n");
  }
  //parent
  else{
    wait(NULL); // wait for child process to finish
  }
  return 1; // return 1 to keep the shell going
}

// return index of first occurrence of string s in char ** args
// return -1 if s is not in args.
int contains_string(char **args, char* s){
  // arguments
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], s) == 0){
      return i;
    }
  }
  return -1;
}


// Sources:

// HW ASSIGNMENT: https://mars-research.github.io/cs5460/2025/homework/hw1-shell/
// EXEC: https://www.geeksforgeeks.org/c/exec-family-of-functions-in-c/
//