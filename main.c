
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>


#define LETTERS 5


[[noreturn]] void error(char* format, ...) {
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
    exit(EXIT_FAILURE);
}


void get_tree() {
    
}


int main(int argc, char** argv) {
    if (argc < 2) {
        error("Expected at least 2 command line arguments, got %i", argc);
    }
    char* cmd = argv[2];
    if (strcmp(cmd, "get_tree") == 0) {
        if (argc != 3) {
            error("Expected exactly 3 command line arguments for get_tree mode, got %i", argc);
        }
        get_tree(argv[3]);
    }
}
