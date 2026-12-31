/**
 * CS 6460 HOMEWORK 4
 * JULIA DUFFY
 * 4/20/2026
 */

#include "types.h"
#include "stat.h"
#include "user.h"

int main(int argc, char *argv[]) {

    int fds[16];
    int i;
    for(i = 0; i < 16; i++) fds[i] = -1;

    // set default stdin, stdout, stderr
    fds[0] = 0;
    fds[1] = 1;
    fds[2] = 2;

    char *args[] = { "ls", "/", 0 };

    int pid = pcreate(args[0], args, fds);

    if(pid < 0){
        exit();
    }
    wait();
    exit();
}