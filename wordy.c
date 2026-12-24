
#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>


// configuration

#ifndef WORD_LENGTH
#define WORD_LENGTH 5
#endif

#ifndef HARD_MODE
#define HARD_MODE false
#endif

// 5 fields, each field is 2 bits long
typedef uint32_t Pattern;
#define PATTERN_MASK 3
#define GRAY 0
#define YELLOW 1
#define GREEN 2
#define INVALID_PATTERN 3
// all greens
#define MAX_PATTERN 682


// base

[[noreturn]] void error(char* format, ...) {
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
    exit(EXIT_FAILURE);
}

static inline void* safe_malloc(size_t size) {
    void* out = malloc(size);
    if (out == NULL) {
        perror("Error in calloc");
        exit(1);
    }
    return out;
}

typedef char Word[WORD_LENGTH];

typedef struct WordList {
    Word* ptr;
    size_t len;
} WordList;

const WordList EMPTY_WORD_LIST = {
    .ptr = NULL,
    .len = 0,
};

WordList guesses = EMPTY_WORD_LIST;
WordList solutions = EMPTY_WORD_LIST;

void destroy_word_list(WordList* list) {
    if (list->ptr != NULL) {
        free(list->ptr);
    }
}

WordList load_word_list_from_file(WordList* list, char* path) {
    destroy_word_list(list);
    FILE* file = fopen(path, "r");
    if (file == NULL) {
        error("Error while reading file '%s': %s", path, strerror(errno));
    }
    size_t len = 0;
    char c;
    while ((c = fgetc(file)) != EOF) {
        if (c == '\n') {
            len++;
        }
    }
    rewind(file);
    WordList out;
    out.len = len;
    out.ptr = safe_malloc(len * (WORD_LENGTH + 1) * sizeof(char));
    size_t line = 0;
    size_t i = 0;
    while ((c = fgetc(file)) != EOF) {
        if (c == '\n') {
            line++;
            i = 0;
        } else {
            out.ptr[line][i] = c;
            i++;
        }
    }
    fclose(file);
    return out;
}


int main(int argc, char** argv) {
    if (argc < 2) {
        error("Expected at least 2 command line arguments, got %i", argc);
    }
    char** starters = &argv[2];
    load_word_list_from_file(&guesses, "guesses.txt");
    load_word_list_from_file(&solutions, "solutions.txt");
    destroy_word_list(&guesses);
    destroy_word_list(&solutions);
}
