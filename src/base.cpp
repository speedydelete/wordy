
#pragma once

#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <concepts>
#include <functional>
#include <utility>
#include <bit>
#include <random>
#include <array>
#include <vector>

#include "params.cpp"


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

std::vector<uint64_t> solution_zobrist_keys;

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

void load_word_lists() {
    all_guesses = load_word_list_from_file("guesses.txt");
    all_solutions = load_word_list_from_file("solutions.txt");
    std::mt19937_64 rng(std::random_device{}());
    std::uniform_int_distribution<uint64_t> dist(0, UINT64_MAX);
    for (size_t i = 0; i < all_solutions.size(); i++) {
        solution_zobrist_keys.push_back(dist(rng));
    }
}


template <typename T, int Mask>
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

namespace std {
    template <>
    struct hash<Pattern> {
        ::uint32_t operator()(const Pattern& value) {
            return value.data;
        }
    };
}

Pattern get_pattern(Word guess, Word answer) {
    static uint8_t counts['z' + 1];
    // clear counts array
    memset(&counts['a'], 0, 'z' - 'a' + 1);
    Pattern out;
    // first resolve greens and add to counts
    for (int i = 0; i < WORD_LENGTH; i++) {
        if (guess[i] == answer[i]) {
            out[i] = GREEN;
        } else {
            counts[(int)answer[i]]++;
        }
    }
    // next go through counts to add yellows
    for (int i = 0; i < WORD_LENGTH; i++) {
        char c = guess[i];
        if (c != answer[i]) {
            uint8_t value = counts[(int)c];
            if (value > 0) {
                out[i] = YELLOW;
            }
        }
    }
    return out;
}


class Possible {

public:

    size_t len;
    size_t count;
    std::vector<uint64_t> data;
    size_t data_len;
    uint64_t key = 0;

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

    bool operator==(const Possible& other) {
        if (len != other.len) {
            return false;
        }
        for (size_t i = 0; i < data_len; i++) {
            if (data[i] != other.data[i]) {
                return false;
            }
        }
        return true;
    }

    void constrain(Word guess, Word answer) {
        Pattern target = get_pattern(guess, answer);
        for (size_t i = 0; i < data_len; i++) {
            uint64_t mask = data[i];
            while (mask) {
                int bit = std::countr_zero(mask);
                size_t real_i = (i * 64) + bit;
                if (target != get_pattern(guess, all_solutions[real_i].data())) {
                    data[i] &= ~(1 << bit);
                    count--;
                    key ^= solution_zobrist_keys[real_i];
                }
                mask &= (mask - 1);
            }
        }
    }

    size_t get_first() {
        for (size_t i = 0; i < data_len; i++) {
            if (data[i] != 0) {
                int bit = std::countr_zero(data[i]);
                return (i * 64) + bit;
            }
        }
        std::unreachable();
    }

};

namespace std {
    template <>
    struct hash<Possible> {
        ::uint64_t operator()(const Possible& value) {
            return value.key;
        }
    };
}
