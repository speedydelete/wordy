
#pragma once

#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <concepts>
#include <iterator>
#include <functional>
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
using WordArray = std::array<char, WORD_LENGTH + 1>;

class WordList {

public:

    std::vector<WordArray> data;

    Word operator[](size_t i) const {
        return data[i].data();
    }

    size_t size() const {
        return data.size();
    }

};

WordList all_guesses;
WordList all_solutions;

std::vector<uint64_t> solution_zobrist_keys;

WordList load_word_list_from_file(const char* path) {
    #define file_error() error("Error while reading file '%s': %s", path, strerror(errno))
    FILE* file = fopen(path, "r");
    if (file == nullptr) {
        file_error();
    }
    WordList out;
    size_t i = 0;
    WordArray current_word;
    current_word.fill('\0');
    char c;
    while (true) {
        c = fgetc(file);
        if (c == EOF) {
            if (ferror(file)) {
                fclose(file);
                file_error();
            } else {
                break;
            }
        } else if (c == '\n') {
            out.data.push_back(current_word);
            i = 0;
            current_word.fill('\0');
        } else {
            current_word[i] = c;
            i++;
        }
    }
    fclose(file);
    #undef file_error
    return out;
}

void load_word_lists() {
    all_guesses = load_word_list_from_file("data/guesses.txt");
    all_solutions = load_word_list_from_file("data/solutions.txt");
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

using PatternBase = uint32_t;

class Pattern {

public:

    // 5 fields, each field is 2 bits long
    PatternBase data;

    Pattern() {
        this->data = 0;
    }

    Pattern(PatternBase data) {
        this->data = data;
    }

    int operator[](int i) const {
        return (data >> (2 * i)) & 3;
    }

    ValueProxy<uint32_t, 3> operator[](int i) {
        return ValueProxy<uint32_t, 3>(data, i * 2);
    }

    bool operator==(const Pattern& other) const = default;

    bool operator<(const Pattern& other) const {
        return data < other.data;
    }

    void print() const {
        // static constexpr const char* SYMBOLS[4] = {"B","Y","G","?"};
        static constexpr const char* SYMBOLS[4] = {"⬛","🟨","🟩","?"};
        for (int i = 0; i < WORD_LENGTH; i++) {
            printf("%s", SYMBOLS[(data >> (i * 2)) & 3]);
        }
    }

};

namespace std {
    template <>
    struct hash<Pattern> {
        ::size_t operator()(const Pattern& value) const noexcept {
            return (::size_t)value.data;
        }
    };
}

const Pattern ALL_GREENS_PATTERN = Pattern(0b10'10'10'10'10);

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

// std::vector<Pattern> all_patterns;

// void init_all_patterns() {
//     PatternBase max = (1ULL << (WORD_LENGTH * 2));
//     for (PatternBase i = 0; i < max; i++) {
//         // make sure there's no 3s
//         bool found = false;
//         PatternBase i2 = i;
//         while (i2) {
//             if ((i2 & 3) == 3) {
//                 found = true;
//                 break;
//             }
//             i2 >>= 2;
//         }
//         if (found) {
//             continue;
//         }
//         all_patterns.push_back(Pattern(i));
//     }
// }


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
        data.assign(data_len, UINT64_MAX);
        size_t mod = len % 64;
        if (mod != 0) {
            data.back() = (1ULL << mod) - 1;
        }
    }

    class Iterator {

    public:

        using iterator_concept = std::forward_iterator_tag;
        using iterator_category = std::input_iterator_tag;
        using value_type = size_t;
        using difference_type = ptrdiff_t;
        using reference = size_t;

        const uint64_t* data = nullptr;
        size_t data_len = 0;
        size_t word_idx = 0;
        uint64_t mask = 0;

        constexpr Iterator() = default;

        constexpr Iterator(const uint64_t* data_, size_t data_len_, size_t word_idx_) {
            data = data_;
            data_len = data_len_;
            word_idx = word_idx_;
            if (word_idx < data_len) {
                mask = data[word_idx];
                if (mask == 0) {
                    advance();
                }
            }
        }

        constexpr void advance() {
            while (++word_idx < data_len) {
                if (data[word_idx] != 0) {
                    mask = data[word_idx];
                    return;
                }
            }
            mask = 0;
        }

        constexpr value_type operator*() const {
            return (word_idx * 64) + std::countr_zero(mask);
        }

        constexpr Iterator& operator++() {
            mask &= (mask - 1);
            if (mask == 0) {
                advance();
            }
            return *this;
        }

        constexpr Iterator operator++(int) {
            Iterator tmp = *this;
            ++(*this);
            return tmp;
        }

        constexpr bool operator==(const Iterator& other) const {
            return word_idx == other.word_idx && mask == other.mask;
        }

    };

    Iterator begin() const {
        return Iterator(data.data(), data_len, 0);
    }

    Iterator end() const {
        return Iterator(data.data(), data_len, data_len);
    }

    Iterator cbegin() const {
        return begin();
    }

    Iterator cend() const {
        return end();
    }

    bool operator[](size_t i) const {
        return (data[i / 64] & (uint64_t{1} << (i % 64))) != 0;
    }

    bool operator==(const Possible& other) const {
        return len == other.len && count == other.count && data == other.data;
    }

    void constrain(Word guess, Pattern target) {
        for (size_t i : *this) {
            if (target != get_pattern(guess, all_solutions[i])) {
                data[i / 64] &= ~(uint64_t{1} << (i % 64));
                count--;
                key ^= solution_zobrist_keys[i];
            }
        }
    }

    void constrain(Word guess, Word answer) {
        constrain(guess, get_pattern(guess, answer));
    }

    size_t get_first() const {
        return *begin();
    }

};


namespace std {
    template <>
    struct hash<Possible> {
        ::size_t operator()(const Possible& value) const {
            return (::size_t)value.key;
        }
    };
}
