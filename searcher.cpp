
#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <concepts>
#include <array>
#include <vector>


// configuration

#ifndef WORD_LENGTH
#define WORD_LENGTH 5
#endif

#ifndef MAX_GUESSES
#define MAX_GUESSES 6
#endif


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

using Word = const char*;
using WordArray = std::array<char, WORD_LENGTH>;
using WordList = std::vector<WordArray>;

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

template<typename T, int Mask>
    requires std::integral<T>
class ValueProxy {

public:

    T& value;
    int shift;

    ValueProxy(T& value, int shift) :
        value(value),
        shift(shift) {}

    ValueProxy& operator=(int x) {
        value &= ~(Mask << shift);
        value |= (x << shift);
        return *this;
    }

    operator int() const {
        return (value >> shift) & Mask;
    }

};


// core wordy engine

const int GRAY = 0;
const int YELLOW = 1;
const int GREEN = 2;

class Pattern {

public:

    // 5 fields, each field is 2 bits long
    uint32_t data = 0;

    int operator[](int i) const {
        return (data >> (2 * i)) & 3;
    }

    ValueProxy<uint32_t, 3> operator[](int i) {
        return ValueProxy<uint32_t, 3>(data, i * 2);
    }

    bool operator==(const Pattern& other) const = default;

};

class Possible {

public:

    size_t len;
    size_t count;
    std::vector<uint64_t> data;
    size_t data_len;

    Possible() {
        len = all_solutions.size();
        count = len;
        data_len = (len + 64 - 1) / 64;
        data.reserve(data_len);
        for (size_t i = 0; i < data_len; i++) {
            data[i] = UINT64_MAX;
        }
    }

    bool operator[](size_t i) const {
        return data[i];
    }

    ValueProxy<uint64_t, 1> operator[](size_t i) {
        return ValueProxy<uint64_t, 1>(data[i / 64], i % 64);
    }

};

Pattern get_pattern(Word guess, Word target) {
    static uint8_t counts['z' + 1];
    // clear counts array
    memset(&counts['a'], 0, 'z' - 'a' + 1);
    Pattern out;
    // first resolve greens and add to counts
    for (int i = 0; i < WORD_LENGTH; i++) {
        if (guess[i] == target[i]) {
            out[i] = GREEN;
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
                out[i] = YELLOW;
            }
        }
    }
    return out;
}

void update_possible(Possible& possible, Word guess, Word answer) {
    Pattern target = get_pattern(guess, answer);
    for (uint32_t i = 0; i < possible.data_len; i++) {
        if (possible.data[i] == 0) {
            continue;
        }
        if (target != get_pattern(guess, all_solutions[i].data())) {
            possible[i] = false;
        }
    }
}


// searcher

class Tree {

public:

    double expected_value;

    // values can be null pointers
    std::something<Pattern, Tree*> data;

};

Tree search(Possible* possible_stack) {
    Possible& possible = possible_stack[0];
    if (possible.count == 1) {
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
