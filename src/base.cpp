
#pragma once

#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
// sometimes it's not defined, so we have to do this
extern int nanosleep(const struct timespec *__requested_time, struct timespec *__remaining);
#include <type_traits>
#include <concepts>
#include <iterator>
#include <functional>
#include <bit>
#include <algorithm>
#include <optional>
#include <random>
#include <array>
#include <vector>

#include "params.cpp"


#define error(format, ...) \
    do { \
        fprintf(stderr, "Error: " format "\n    at %s:%llu\n" __VA_OPT__(,) __VA_ARGS__, __FILE__, (unsigned long long int)__LINE__); \
        exit(EXIT_FAILURE); \
    } while (0)


template <std::integral T, std::integral U>
constexpr std::common_type_t<T, U> ceil_div(T _x, U _y) {
    using W = std::common_type_t<T, U>;
    W x = _x;
    W y = _y;
    return (x + y - 1) / y;
}


#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    #ifdef _MSC_VER
        #include <intrin.h>
    #else
        #include <x86intrin.h>
    #endif
    uint64_t read_counter() {
        return __rdtsc();
    }
#elif defined(__aarch64__)
    uint64_t read_counter() {
        uint64_t val;
        __asm__ volatile("mrs %0, cntvct_el0" : "=r" (val));
        return val;
    }
#elif defined(__riscv) && __riscv_xlen == 64
    uint64_t read_counter() {
        uint64_t cycles;
        __asm__ volatile("rdcycle %0" : "=r"(cycles));
        return cycles;
    }
#elif defined(__powerpc__) || defined(__ppc__)
    uint64_t read_counter() {
        uint64_t tb;
        __asm__ volatile("mfspr %0, 268" : "=r"(tb));
        return tb;
    }
#else
    static uint64_t read_counter() {
        return __builtin_readcyclecounter();
    }
#endif

static double cycles_per_second;

void calibrate_time() {
    struct timespec request;
    struct timespec remainder;
    // 0.01 seconds
    request.tv_sec = 0;
    request.tv_nsec = 10000000L;
    uint64_t start = read_counter();
    nanosleep(&request, &remainder);
    uint64_t end = read_counter();
    cycles_per_second = (end - start) * 100;
}

double get_time() {
    return (double)(read_counter()) / cycles_per_second;
}


using Word = const char*;
using WordArray = std::array<char, WORD_LENGTH + 1>;

class WordList {

public:

    std::vector<WordArray> data;

    Word operator[](WordIndex i) const {
        return data[i].data();
    }

    WordIndex size() const {
        return data.size();
    }

    auto begin() {
        return data.begin();
    }

    auto end() {
        return data.end();
    }

    std::optional<WordIndex> index_of(Word word) {
        WordArray array;
        strncpy(array.data(), word, WORD_LENGTH + 1);
        auto value = std::find(data.begin(), data.end(), array);
        if (value == data.end()) {
            return std::nullopt;
        } else {
            return std::distance(data.begin(), value);
        }
    }

    void append(WordArray word) {
        data.push_back(word);
    }

};

WordList word_list;

std::vector<uint64_t> solution_zobrist_keys;
uint64_t all_solutions_zobrist_key = 0;

WordList load_word_list_from_file(const char* path) {
    FILE* file = fopen(path, "r");
    if (file == nullptr) {
        error("Cannot read file '%s': %s", path, strerror(errno));
    }
    WordList out;
    size_t i = 0;
    WordArray current_word;
    current_word.fill('\0');
    int c;
    while (true) {
        c = fgetc(file);
        if (c == EOF) {
            if (ferror(file)) {
                const char* msg = strerror(errno);
                fclose(file);
                error("Cannot read file '%s': %s", path, msg);
            } else {
                break;
            }
        } else if (c == '\n') {
            // do nothing on blank lines
            if (i > 0) {
                
                out.append(current_word);
                i = 0;
                current_word.fill('\0');
            }
        } else {
            if (i < WORD_LENGTH) {
                current_word[i] = c;
                i++;
            }
        }
    }
    if (i > 0) {
        out.append(current_word);
    }
    fclose(file);
    return out;
}

void load_word_lists() {
    word_list = load_word_list_from_file("data/words.txt");
    if (word_list.size() != GUESS_COUNT) {
        error("Word list is not of right size (expected %zu, got %zu)", (size_t)GUESS_COUNT, (size_t)word_list.size());
    }
    std::mt19937_64 rng(13664);
    std::uniform_int_distribution<uint64_t> dist(0, UINT64_MAX);
    for (WordIndex i = 0; i < SOLUTION_COUNT; i++) {
        uint64_t key = dist(rng);
        solution_zobrist_keys.push_back(key);
        all_solutions_zobrist_key ^= key;
    }
}


constexpr int GRAY = 0;
constexpr int YELLOW = 1;
constexpr int GREEN = 2;

class Pattern {

public:

    PatternUint value;

    Pattern() {
        this->value = 0;
    }

    Pattern(PatternUint value) {
        this->value = value;
    }

public:

    static Pattern parse(char* str) {
        Pattern out;
        // manual for loop for length checking reasons
        int i = 0;
        while (str[i] != '\0') {
            if (i >= WORD_LENGTH) {
                error("Invalid pattern: '%s' (too long)", str);
            }
            char c = tolower(str[i]);
            if (c == 'b') {
                out.set(i, GRAY);
            } else if (c == 'y') {
                out.set(i, YELLOW);
            } else if (c == 'g') {
                out.set(i, GREEN);
            } else {
                error("Invalid pattern: '%s' (invalid character: %c)", str, c);
            }
            i++;
        }
        if (i != WORD_LENGTH) {
            error("Invalid pattern: '%s' (too short)", str);
        }
        return out;
    }

    operator PatternUint() const {
        return value;
    }

    int operator[](int i) const {
        return (value / POWERS_OF_3[i]) % 3;
    }

    void set(int i, int x) {
        int power = POWERS_OF_3[i];
        value -= ((value / power) % 3) * power;
        value += x * power;
    }

    bool operator==(const Pattern& other) const = default;

    bool operator<(const Pattern& other) const {
        return value < other.value;
    }

    void print() const {
        // static constexpr const char* SYMBOLS[4] = {"B","Y","G"};
        static constexpr const char* SYMBOLS[4] = {"⬛","🟨","🟩"};
        for (int i = 0; i < WORD_LENGTH; i++) {
            printf("%s", SYMBOLS[(*this)[i]]);
        }
    }

};

namespace std {
    template <>
    struct hash<Pattern> {
        ::size_t operator()(const Pattern& value) const noexcept {
            return (::size_t)value.value;
        }
    };
}

const Pattern ALL_GREENS_PATTERN = Pattern(PATTERN_COUNT - 1);

const Pattern INVALID_PATTERN = Pattern(PATTERN_COUNT + 1);

Pattern get_pattern_slow(Word guess, Word answer) {
    // zero-initialized
    uint8_t counts[27] = {};
    Pattern out = Pattern(0);
    // first resolve greens and add to counts
    for (int i = 0; i < WORD_LENGTH; i++) {
        if (guess[i] == answer[i]) {
            out.set(i, GREEN);
        } else {
            counts[answer[i] - 'a']++;
        }
    }
    // next go through counts to add yellows
    for (int i = 0; i < WORD_LENGTH; i++) {
        char c = guess[i];
        if (c != answer[i]) {
            uint8_t value = counts[c - 'a'];
            if (value > 0) {
                out.set(i, YELLOW);
                counts[c - 'a']--;
            }
        }
    }
    return out;
}

std::vector<Pattern> precomputed_patterns;

void precompute_patterns() {
    for (WordIndex i = 0; i < GUESS_COUNT; i++) {
        for (WordIndex j = 0; j < SOLUTION_COUNT; j++) {
            precomputed_patterns.push_back(get_pattern_slow(word_list[i], word_list[j]));
        }
    }
}

Pattern get_pattern(WordIndex guess_i, WordIndex solution_i) {
    return precomputed_patterns[guess_i * SOLUTION_COUNT + solution_i];
}

// std::vector<Pattern> all_patterns;

// void init_all_patterns() {
//     PatternBase max = ((uint64_t)1 << (WORD_LENGTH * 2));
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

    static constexpr size_t DATA_LENGTH = ceil_div(SOLUTION_COUNT, 64);

    WordIndex count = SOLUTION_COUNT;
    std::array<uint64_t, DATA_LENGTH> data = []() -> auto {
        std::array<uint64_t, DATA_LENGTH> out;
        for (size_t i = 0; i < DATA_LENGTH; i++) {
            out[i] = UINT64_MAX;
        }
        int mod = SOLUTION_COUNT % 64;
        if (mod != 0) {
            out[DATA_LENGTH - 1] = ((uint64_t)1 << mod) - 1;
        }
        return out;
    }();
    uint64_t key = 0;

    class Iterator {

    public:

        using iterator_concept = std::forward_iterator_tag;
        using iterator_category = std::input_iterator_tag;
        using value_type = WordIndex;
        using difference_type = ptrdiff_t;
        using reference = WordIndex;

        const uint64_t* data = nullptr;
        WordIndex i = 0;
        uint64_t mask = 0;

        constexpr Iterator() = default;

        constexpr Iterator(const uint64_t* data_, WordIndex i_) {
            data = data_;
            i = i_;
            if (i < DATA_LENGTH) {
                mask = data[i];
                if (mask == 0) {
                    advance();
                }
            }
        }

        constexpr void advance() {
            while (++i < DATA_LENGTH) {
                if (data[i] != 0) {
                    mask = data[i];
                    return;
                }
            }
            mask = 0;
        }

        constexpr value_type operator*() const {
            return (i * 64) + std::countr_zero(mask);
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
            return i == other.i && mask == other.mask;
        }

    };

    Iterator begin() const {
        return Iterator(data.data(), 0);
    }

    Iterator end() const {
        return Iterator(data.data(), DATA_LENGTH);
    }

    Iterator cbegin() const {
        return begin();
    }

    Iterator cend() const {
        return end();
    }

    bool operator[](WordIndex i) const {
        return (data[i / 64] & ((uint64_t)1 << (i % 64)));
    }

    void clear_empty() {
        count = 0;
        data.fill(0);
        key = all_solutions_zobrist_key;
    }

    void add(WordIndex i) {
        uint64_t mask = uint64_t{1} << (i % 64);
        size_t word = i / 64;
        if ((data[word] & mask) == 0) {
            data[word] |= mask;
            count++;
            key ^= solution_zobrist_keys[i];
        }
    }

    void remove(WordIndex i) {
        data[i / 64] &= ~((uint64_t)1 << (i % 64));
        count--;
        key ^= solution_zobrist_keys[i];
    }

    bool operator==(const Possible& other) const {
        return count == other.count && data == other.data;
    }

    void constrain(WordIndex guess_i, Pattern target) {
        // manual loop here is in fact faster
        for (size_t i = 0; i < DATA_LENGTH; i++) {
            uint64_t mask = data[i];
            while (mask) {
                int bit = std::countr_zero(mask);
                size_t real_i = (i * 64) + bit;
                if (target != get_pattern(guess_i, real_i)) {
                    data[i] &= ~((uint64_t)1 << bit);
                    count--;
                    key ^= solution_zobrist_keys[real_i];
                }
                mask &= (mask - 1);
            }
        }
    }

    void constrain_slow(Word guess, Pattern target) {
        for (WordIndex i : *this) {
            if (target != get_pattern_slow(guess, word_list[i])) {
                data[i / 64] &= ~((uint64_t)1 << (i % 64));
                count--;
                key ^= solution_zobrist_keys[i];
            }
        }
    }

    void constrain_slow(Word guess, Word answer) {
        constrain_slow(guess, get_pattern_slow(guess, answer));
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
