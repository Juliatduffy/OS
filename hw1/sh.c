/**
 * Author: Julia Duffy
 * Date: 1/24/26
 * University of Utah - CS 6460
 */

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

char* sh_read_line(void);
int sh_execute(char**);
int sh_launch(char **, char* , char* , int, int);
void print_stuff(char** );
int count_cmds(char**);
char* parse_on_token(char**, char*, int*);
char** parse_command(char**);
char** split_line(char*, int*, char*);

char * history[10];
int history_amount_allocated = 0;
int history_cmd_count = 0;

/**
 * This function runs in a loop, and provides a prompt to the user every time the loop executes
 * Once the user enters a command, 
 *  - it calls sh_read_line to read the command
 *  - sh_split_line to parse it
 *  - and finally sh_execute to execute the command. 
 * Then the user is given another prompt and the loop repeats.
 */
int main(int argc, char **argv)
{
  char* line;
  char** commands;
  char** args;
  int num_args = 0;
  int status;
  do {
    sleep(.2);
    printf("utsh$ ");
    line = sh_read_line();

    // handle history
    history[history_cmd_count] = malloc(strlen(line) * sizeof(char));
    strcpy(history[history_cmd_count], line);
    history_cmd_count++;

    // handle multiple commands
    commands = split_line(line, &num_args, ";");
    for(int i = 0; i < num_args; i++) {
      // split up command into tokens
      args = split_line(commands[i], NULL, SH_TOK_DELIM);
      // execute command
      status = sh_execute(args);
      free(args);
    }
    free(commands);
   
  } while (status);

  // free history before exiting
  for(int i = 0; i < history_cmd_count; i++){
    free(history[i]);
  }
  return EXIT_SUCCESS;
}

/**
 *  Separates the given string "args" into an array of strings, 
 *  separating by a given delimiter.
 */
char** split_line(char* line, int* num_commands, char* delim){
  int bufsize = SH_TOK_BUFSIZE;
  int position = 0;
  if(num_commands) *num_commands = 1;
  char **tokens = malloc(bufsize * sizeof(char *));
  char *token, **tokens_backup;

  if (!tokens) {
    fprintf(stderr, "sh: allocation error\n");
    exit(EXIT_FAILURE);
  }

  token = strtok(line, delim);
  while (token != NULL) {
    tokens[position] = token;
    if(num_commands) (*num_commands)++;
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

    token = strtok(NULL, delim);
  }
  tokens[position] = NULL;
  return tokens;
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
      //fprintf(stderr, "EOF\n");
      exit(EXIT_SUCCESS);
    } else {
      fprintf(stderr, "Value of errno: %d\n", errno);
      exit(EXIT_FAILURE);
    }
  }
  return line;
}

/**
 * Parse and execute shell commands.
 * - handles <, >, and | tokens
*/
int sh_execute(char **args)
{
  if (args[0] == NULL) {
    return 1; 
  }

  int bg = 0;

  // parse for history and &
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], "history") == 0){
      for(int i = 0; i < history_cmd_count; i++){
        printf("%d %s",i+1, history[i]);
      }
      return 1;
    }
    else if(strcmp(args[i], "&") == 0){
      if(args[i+1] == NULL ){
        bg = 1;
        args[i] = NULL;
      }
      else{
        printf("Invalid use of &\n");
        return 1;
      }
    }
  }

  // parse for redirect tokens
  int error = 0;
  char* new_input = parse_on_token(args, "<", &error);
  char* new_output = parse_on_token(args, ">", &error);
  if(error){
    printf("Missing name for redirect.\n");
    return 1;
  }
  
  // parse for cd
  char* cd_path = parse_on_token(args, "cd", &error);
  if(cd_path){
    if(error){
       printf("Missing path for cd.\n");
       return 1;
    }
    else if(chdir(cd_path) < 0) {
      printf("Cannot cd %s\n", cd_path);
      return 1;
    }
  }

  // count number of commands (# pipes + 1)
  int num_commands = count_cmds(args); 

  return sh_launch(args, new_input, new_output, num_commands, bg);
}

/*
Looks for token s. If s is found,
  - it is removed from the array (all elements shifted left)
  - the following token is set to null (the filename for the redirection)
  - the file to redirect to/from is returned
*/
char* parse_on_token(char** args, char* s, int* error){
  // Look for redirect token s
  int idx = -1;
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], s) == 0){
      idx = i;
    }
  }
  // if args contains redirect token 
  if(idx >= 0){
    // signal error if no file given
    if(args[idx + 1] == NULL) {
      *error = 1;
      return NULL;
    };
    // extract file name into new_location
    size_t length = strlen(args[idx + 1]);
    char *file_name = malloc(length + 1);
    strcpy(file_name, args[idx+1]); 
    
    // shift everything left by 2
    while(args[idx] != NULL){
      if(args[idx+2] == NULL){
        args[idx] = NULL;
        args[idx+1] = NULL;
      }
      else{
        strcpy(args[idx], args[idx+2]);
      }
      idx++;
    }
    return file_name;
  }
  return NULL; // no redirect token found
}


/* 
Counts total number of commands in the argument
*/
int count_cmds(char** args){
  int count = 1;
   for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], "|") == 0){
      count++;
    }
  }
  return count;
}
/* 
Removes next |, returns pointer to next command
*/
char** parse_command(char** args){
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
int sh_launch(char **args, char* redirect_in, char* redirect_out, int num_commands, int bg){
  
  // create N-1 pipes where N is the number of commands we must run
  int pipes[num_commands-1][2];
  for(int i = 0; i < num_commands - 1; i++) {
    if(pipe(pipes[i]) == -1) {
      printf("Error creating pipe!\n");
      exit(1);
    }
  }
  // store a pointer to the next command
  char** next_command = args;

  // this loop forks a new child for each command and sets up piping for each child.
  for(int i = 0; i < num_commands; i++){ 

    // split argument based on where the next "|" is and store pointer to next argument.  
    args = next_command;
    if(i < num_commands-1){
      next_command = parse_command(args);
    }
    // fork a new process
    int pid = fork();

    // fork error
    if (pid < 0){ 
      printf("Error creating child process!\n");
      exit(1);
    }

    // CHILD PROCESS
    if(pid == 0){ 

      // handle redirect input (only applicable to first command)
      if(redirect_in && i == 0){
        close(0); 
        if(open(redirect_in, O_RDONLY) == -1){
          printf("Cannot find that file!\n");
          exit(1);
        }
      }
      // handle redirect output (only applicable to last command)
      if(redirect_out && i == num_commands-1){ 
        close(1);
        if(open(redirect_out, O_WRONLY | O_CREAT , 0644) == -1){
          printf("Cannot find that file!\n");
          exit(1);
        }
      }
      // everything except first process reads from the previous pipe
      if(i > 0){
        int* previous_pipe = pipes[i-1];
        close(0);
        dup(previous_pipe[0]);         
      }
      // everything except last process writes to a new pipe
      if(i < num_commands - 1){
        int* current_pipe = pipes[i];
        close(1);
        dup(current_pipe[1]);         
      }
      // close all unused pipes
      for(int j = 0; j < num_commands-1; j++){
        for(int k = 0; k < 2; k++){
          close(pipes[j][k]);
        }
      }
      // execute the current process, return error if there is an issue
      execvp(args[0], args); 
      printf("Sorry! That command is not supported.\n");
      exit(1);
    }
  }

  // PARENT PROCESS

  // close all pipes in the parent process
  for(int i = 0; i < num_commands-1; i++){
    for(int j = 0; j < 2; j++){
      close(pipes[i][j]);
    }
  }

  if(!bg){
    // wait for all children to finish in parent
    for (int i = 0; i < num_commands; i++) {
      wait(NULL);
    }
  }

  // return 1 to keep the shell going
  return 1;
}

/* 
debug vibes
*/
void print_stuff(char **args){
  printf("PRINT STUFF\n");
  for (int i = 0; args[i] != NULL; i++) {
    printf("arg %d: %s\n", i, args[i]);
  }
}

// Sources:

// HW ASSIGNMENT: https://mars-research.github.io/cs5460/2025/homework/hw1-shell/
// EXEC: https://www.geeksforgeeks.org/c/exec-family-of-functions-in-c/
// https://stackoverflow.com/questions/60804552/pipe-two-or-more-shell-commands-in-c-using-a-loop 

