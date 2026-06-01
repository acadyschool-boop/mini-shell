#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include "try.h"



int main(){
    int fd = try(open("file" , O_TRUNC|O_WRONLY ,0222));
    try(dup2(fd , STDOUT_FILENO));
    try(close(fd));
    char buf[] = "hello word\n";
    write(STDOUT_FILENO , buf , sizeof(buf));
    char buf2[] = "salut bg\n";
    write(STDOUT_FILENO , buf2 , sizeof(buf2));
}