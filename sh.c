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
int sh_launch(char **, char*, char*, int);
int contains_string(char **, char*);
char* trim_command(char**, int);
void print_stuff(char** );
int count_cmds(char**);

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
    return 1;  // An empty command was entered.
  }

  // char *strcpy(char *dest, const char *src);
  int redirect_in = contains_string(args, "<");
  int redirect_out = contains_string(args, ">");
  int num_commands = count_cmds(args);

  char* new_input = NULL;
  char* new_output = NULL;

  // for each command:
  if(redirect_in >=0){
    new_input = trim_command(args, redirect_in);
  }
  if(redirect_out >=0 ){
    new_output = trim_command(args, redirect_out);
  }

  return sh_launch(args, new_input, new_output, num_commands);   // launch
}

// Remove element at idx, extract new input / output location
char* trim_command(char** args, int idx){
  size_t length = strlen(args[idx + 1]);
  char *new_location = malloc(length + 1);
  strcpy(new_location, args[idx+1]); 
  args[idx] = NULL;
  return new_location;
}

/* 
return index of first occurrence
of string s in char ** args
return -1 if s is not in args.
*/ 
int contains_string(char **args, char* s){
  // arguments
  for (int i = 0; args[i] != NULL; i++) {
    if(strcmp(args[i], s) == 0){
      return i;
    }
  }
  return -1;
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

/*
Executes a command

if we have a pipe | , pass child output into parent input
*/
int sh_launch(char **args, char* in, char* out, int num_commands){

  int p[2];
  pipe(p);
  
  // child 1
  int pid1 = fork();
  if (pid1 < 0){ 
    printf("Error creating child process!\n");
  }

  if(pid1 == 0){  
    if(in){
      close(0); 
      if(open(in, O_RDONLY)== -1){
        printf("Cannot find that file!\n");
        return 1;
      }
    }
    if(out){ // && not piping??
      //printf("out\n");
      close(1);
      if(open(out, O_WRONLY | O_CREAT , 0644) == -1){
        printf("Cannot find that file!\n");
        return 1;
      }
    }
    if(num_commands > 1){
      int pipe_idx = contains_string(args, "|");
      close(p[0]); // Close unused read end
      dup2(p[1], 1); // Redirect std out to be pipe write end (1 points to pipe now)
      close(p[1]); // Close old pipe write end (we wont use it and could cause us to get stuck waiting)
      args[pipe_idx] = NULL;
    }
      execvp(args[0], args); 
      printf("Not a program!\n");
    }
  
  // child 2
  if(num_commands > 1) {
    int pid2 = fork();
    if (pid2 < 0){ 
      printf("Error creating child process!\n");
    }
    if(pid2 == 0){  
      if(out){
        close(1);
        if(open(out, O_WRONLY | O_CREAT , 0644) == -1){
          printf("Cannot find that file!\n");
          return 1;
        }
      }
      int pipe_idx = contains_string(args, "|");
      close(p[1]); // Close unused write end, bc we will write to std out
      dup2(p[0], 0); // Make 0 / stdin point to pipe read end
      close(p[0]); // close the other fd pointing to pipe read end bc we will use 0 to refer to this
      execvp(args[pipe_idx + 1], args + pipe_idx + 1); 
      printf("Not a program!\n");
    }
    // parent for piped processes 
    else  {
      close(p[0]); // close both pipe end, wait for both children
      close(p[1]);
      waitpid(pid1, NULL, 0);
      waitpid(pid2, NULL, 0);
      return 1; // return 1 to keep the shell going
    }
  }
  // parent for single processes 
  wait(NULL);
  return 1; // return 1 to keep the shell going
}

// redirect child's std out end to pipe's write end
// redirect parent's read end / std in to pipe's read end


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


// remove somthing and keep the rest as part of args

// while(args[idx] != NULL){
//   if(args[idx+1] == NULL){
//     args[idx] = NULL;
//   }
//   else{
//     strcpy(args[idx], args[idx+1]);
//   }
//   idx++;
// }