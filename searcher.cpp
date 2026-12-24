
#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <array>
#include <vector>
#include <bitset>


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

[[noreturn]] void error(const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    vfprintf(stderr, format, ap);
    va_end(ap);
    exit(EXIT_FAILURE);
}

template<typename T>
T* safe_malloc(size_t len) {
    void* out = malloc(sizeof(T) * len);
    if (out == nullptr) {
        error("In malloc(): %s", strerror(errno));
    }
    return (T*)out;
}

template<typename T>
T* safe_malloc() {
    return safe_malloc<T>(1);
}

using Word = char*;
using WordArray = std::array<char, WORD_LENGTH>;
using WordList = std::vector<WordArray>;
using Possible = std::vector<bool>;

WordList all_guesses;
WordList all_solutions;

WordList load_word_list_from_file(const char* path) {
    FILE* file = fopen(path, "r");
    if (file == NULL) {
        error("Error while reading file '%s': %s", path, strerror(errno));
    }
    WordList out;
    size_t i = 0;
    WordArray current_word;
    char c;
    while (true) {
        c = fgetc(file);
        if (c == EOF) {
            if (ferror(file)) {
                fclose(file);
                error("Error while reading file '%s': %s", path, strerror(errno));
            } else {
                break;
            }
        } else if (c == '\n') {
            out.push_back(current_word);
            i = 0;
        } else {
            current_word[i] = c;
            i++;
        }
    }
    fclose(file);
    return out;
}


Pattern get_pattern(const char* guess, const char* target) {
    static uint8_t counts['z' + 1];
    // clear counts array
    memset(&counts['a'], 0, 'z' - 'a' + 1);
    Pattern pattern = 0;
    // first resolve greens and add to counts
    for (int i = 0; i < WORD_LENGTH; i++) {
        if (guess[i] == target[i]) {
            pattern |= GREEN * (1 << (i * 2));
        } else {
            counts[(int)target[i]]++;
        }
    }
    // next go through counts to add yellows
    for (int i = 0; i < WORD_LENGTH; i++) {
        char c = guess[i];
        if (c != target[i]) {
            uint8_t value = counts[(int)c];
            if (value > 0) {
                pattern |= YELLOW * (1 << (i * 2));
            }
        }
    }
    return pattern;
}

void update_possible(Possible* possible, char* guess, char* answer) {
    Pattern target = get_pattern(guess, answer);
    for (uint32_t i = 0; i < possible_len_bytes; i++) {
        if (possible->data[i] == 0) {
            continue;
        }
    }
    for (uint32_t i = 0; i < all_solutions.len; i++) {
        if (!possible->data[i]) {
            continue;
        }
        if (target != get_pattern(guess, all_solutions.ptr[i])) {
            possible->data[i] = false;
            possible->count--;
        }
    }
}

void update_guessable(bool* guessable, char* guess, char* answer) {
    Pattern target = get_pattern(guess, answer);
    for (uint32_t i = 0; i < all_guesses.len; i++) {
        if (!guessable[i]) {
            continue;
        }
        if (target != get_pattern(guess, all_guesses.ptr[i])) {
            guessable[i] = false;
        }
    }
}


int main(int argc, char** argv) {
    if (argc < 2) {
        error("Expected at least 2 command line arguments, got %i", argc);
    }
    char** starters = &argv[2];
    all_guesses = load_word_list_from_file("guesses.txt");
    all_solutions = load_word_list_from_file("solutions.txt");
}
