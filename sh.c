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
int sh_launch(char **, char* , char* , int);
void print_stuff(char** );
int count_cmds(char**);
char* parse_redirect(char** args, char* s);
char** parse_command(char** args, int, char*);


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

  // instead, split command into array of string commads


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

/**
   @brief Execute shell built-in or launch program.
   Task
    - Extend sh_execute to recognize < and > tokens

    (In the child process only)
    - Close the appropriate standard file descriptor:
    - close / open to redirect

    - Remove redirection tokens and filenames from 
      the argument list before calling exec.
   @param args Null terminated list of arguments.
   @return 1 if the shell should continue running, 0 if it should terminate
*/
int sh_execute(char **args)
{
  if (args[0] == NULL) {
    return 1; 
  }

  // parse special tokens (<, >, |)
  int num_commands = count_cmds(args);
  char* new_input = parse_redirect(args, "<");
  char* new_output = parse_redirect(args, ">");


  return sh_launch(args, new_input, new_output, num_commands);
}

/*
Looks for token s. If s is found
  - it is removed from the array (all elements shifted left)
  - the following token is set to null (the filename for the redirection)
  - the file to redirect to/from is returned
*/
char* parse_redirect(char** args, char* s){
  // Look for s, if found, store index of s in idx
  int idx = -1;
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], s) == 0){
      idx = i;
    }
  }
  // if args contains s grab the filename after it, set s+1 to be NULL
  if(idx >= 0){
    size_t length = strlen(args[idx + 1]);
    char *new_location = malloc(length + 1);
    strcpy(new_location, args[idx+1]); 
    args[idx + 1] = NULL;
    // shift all following elements left, overriding s
    while(args[idx] != NULL){
      if(args[idx+1] == NULL){
        args[idx] = NULL;
      }
      else{
        strcpy(args[idx], args[idx+1]);
      }
      idx++;
    }
    return new_location;
  }
  // if s is not contained in string return null
  return NULL;
}

int count_cmds(char** args){
  int count = 1;
   for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], "|") == 0){
      count++;
    }
  }
  return count;
}

// Removes next |, returns pointer to next command
char** parse_command(char** args, int command, char* redirect_in){
  int idx = 0;
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], "|") == 0){
      idx = i;
      break;
    }
  }
  args[idx] = NULL;
  return args+ idx + 1;
}

/*
Executes a command. 
*/
int sh_launch(char **args, char* redirect_in, char* redirect_out, int num_commands){
  
  int pipes[num_commands-1][2];
  for(int i = 0; i < num_commands - 1; i++) {
    pipe(pipes[i]); // add error checking
  }

  char** next_command = args;
  // fork for every command
  for(int i = 0; i < num_commands; i++){   
    args = next_command;
    if(i < num_commands-1){
      next_command = parse_command(args, i, redirect_in);
    }
    int pid = fork();

    if (pid < 0){ 
      printf("Error creating child process!\n");
    }
    if(pid == 0){ 
      // HANDLE REDIRECT  
      if(redirect_in && i == 0){
        close(0); 
        if(open(redirect_in, O_RDONLY) == -1){
          printf("Cannot find that file!\n");
          return 1;
        }
      }
      if(redirect_out && i == num_commands-1){ 
        close(1);
        if(open(redirect_out, O_WRONLY | O_CREAT , 0644) == -1){
          printf("Cannot find that file!\n");
          return 1;
        }
      }
      if(i > 0){
        int* previous_pipe = pipes[i-1];
        dup2(previous_pipe[0], 0);          // if not first command read from prev pipe
      }
      if(i < num_commands - 1){
        int* current_pipe = pipes[i];
        dup2(current_pipe[1], 1);         // if not last command write to current pipe
      }
      // close all unused pipes
      for(int j = 0; j < num_commands-1; j++){
        for(int k = 0; k < 2; k++){
          close(pipes[j][k]);
        }
      }
      execvp(args[0], args); 
      printf("Sorry! That command is not supported\n");
      exit(1);
    }
  }

  // close all pipes in the parent process
  for(int i = 0; i < num_commands-1; i++){
    for(int j = 0; j < 2; j++){
      close(pipes[i][j]);
    }
  }
  // wait for all children to finish in parent
  for (int i = 0; i < num_commands; i++) {
    wait(NULL);
  }
  return 1;
}

// debug life
void print_stuff(char **args){
  printf("PRINT STUFF! args: \n");
  // arguments
  for (int i = 0; args[i] != NULL; i++) {
    printf("arg %d: %s\n", i, args[i]);
  }
  printf("done\n");
}

// Sources:

// HW ASSIGNMENT: https://mars-research.github.io/cs5460/2025/homework/hw1-shell/
// EXEC: https://www.geeksforgeeks.org/c/exec-family-of-functions-in-c/
// https://stackoverflow.com/questions/60804552/pipe-two-or-more-shell-commands-in-c-using-a-loop 


        
// HANDLE REDIRECT  
// char* redirect_in = split_string_array(args, "<");
// if(redirect_in){
//   close(0); 
//   if(open(redirect_in, O_RDONLY)== -1){
//     printf("Cannot find that file!\n");
//     return 1;
//   }
// }
// char* redirect_out = split_string_array(args, ">");
// if(redirect_out){ 
//   //printf("out\n");
//   close(1);
//   if(open(redirect_out, O_WRONLY | O_CREAT , 0644) == -1){
//     printf("Cannot find that file!\n");
//     return 1;
//   }
// }