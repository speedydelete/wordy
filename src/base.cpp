
#pragma once

#include <stddef.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <concepts>
#include <iterator>
#include <functional>
#include <bit>
#include <utility>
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


template <std::integral T>
constexpr T ceil_div(T x, T y) {
    return (x + y - 1) / y;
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
        auto value = std::ranges::find(data, array);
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

    static Pattern parse(const char* str) {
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

char iwbtwb_string_patterns[PATTERN_COUNT][6];

void precompute_patterns() {
    for (WordIndex i = 0; i < GUESS_COUNT; i++) {
        for (WordIndex j = 0; j < SOLUTION_COUNT; j++) {
            precomputed_patterns.push_back(get_pattern_slow(word_list[i], word_list[j]));
        }
    }
    for (PatternUint i = 0; i < PATTERN_COUNT; i++) {
        Pattern pattern = Pattern(i);
        for (int j = 0; j < WORD_LENGTH; j++) {
            iwbtwb_string_patterns[i][j] = '0' + pattern[j];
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
    // Placed first so len + mode share the next 8-byte slot (sizeof(Possible) == 32 on 64-bit).
    uint64_t key = 0;
    WordIndex len = 0;

private:
    enum Mode : uint8_t {
        INLINE,
        VECTOR,
        BITSET,
    };

    Mode mode = INLINE;

    struct VectorData {
        WordIndex* ptr;
        WordIndex capacity;
    };

    static constexpr WordIndex INLINE_SIZE = ([]() -> WordIndex {
        union Data {
            VectorData vector_data;
            uint64_t* bitset_ptr;
        };
        return static_cast<WordIndex>(sizeof(Data) / sizeof(WordIndex));
    })();

    static constexpr WordIndex BITSET_LEN = ceil_div<WordIndex>(SOLUTION_COUNT, 64);
    static constexpr WordIndex START_VECTOR_CAPACITY = INLINE_SIZE * 2;
    static constexpr WordIndex MAX_VECTOR_CAPACITY =
        static_cast<WordIndex>((BITSET_LEN * sizeof(uint64_t)) / sizeof(WordIndex));

    union {
        WordIndex inline_data[INLINE_SIZE] = {};
        VectorData vector_data;
        uint64_t* bitset_ptr;
    };

    template<typename T>
    static T* safe_malloc(size_t len) {
        size_t bytes = sizeof(T) * len;
        void* p = malloc(sizeof(T) * len);
        if (!p) {
            error("Error while allocating %zu bytes: %s", bytes, strerror(errno));
        }
        return (T*)p;
    }

    template<typename T>
    static T* safe_realloc(T* ptr, size_t new_len) {
        size_t bytes = sizeof(T) * new_len;
        void* p = realloc(ptr, bytes);
        if (!p) {
            error("Error while reallocating to %zu bytes: %s", bytes, strerror(errno));
        }
        return (T*)p;
    }

    void upgrade_to_vector() {
        WordIndex* ptr = safe_malloc<WordIndex>(START_VECTOR_CAPACITY);
        memcpy(ptr, inline_data, len * sizeof(WordIndex));
        vector_data.ptr = ptr;
        vector_data.capacity = START_VECTOR_CAPACITY;
        mode = VECTOR;
    }

    void grow_vector() {
        WordIndex new_cap = static_cast<WordIndex>(
            std::min<size_t>(static_cast<size_t>(vector_data.capacity) * 2, MAX_VECTOR_CAPACITY)
        );
        vector_data.ptr = safe_realloc(vector_data.ptr, new_cap);
        vector_data.capacity = new_cap;
    }

    void upgrade_to_bitset() {
        if (mode == BITSET) {
            return;
        }
        const WordIndex* from_ptr = (mode == INLINE) ? inline_data : vector_data.ptr;
        uint64_t bitset_data[BITSET_LEN] = {};
        for (WordIndex i = 0; i < len; i++) {
            WordIndex word = from_ptr[i];
            bitset_data[word / 64] |= (uint64_t{1} << (word % 64));
        }
        if (mode == VECTOR) {
            free(vector_data.ptr);
        }
        bitset_ptr = safe_malloc<uint64_t>(BITSET_LEN);
        memcpy(bitset_ptr, bitset_data, BITSET_LEN * sizeof(uint64_t));
        mode = BITSET;
    }

    void extract_bits(WordIndex* dst) const {
        size_t out = 0;
        for (size_t i = 0; i < BITSET_LEN; i++) {
            uint64_t mask = bitset_ptr[i];
            while (mask) {
                int bit = std::countr_zero(mask);
                dst[out++] = static_cast<WordIndex>(i * 64 + bit);
                mask &= (mask - 1);
            }
        }
    }

    void maybe_downgrade() {
        if (mode == BITSET) {
            if (len <= INLINE_SIZE) {
                WordIndex tmp[INLINE_SIZE] = {};
                extract_bits(tmp);
                free(bitset_ptr);
                memcpy(inline_data, tmp, len * sizeof(WordIndex));
                mode = INLINE;
            } else if (len <= MAX_VECTOR_CAPACITY) {
                WordIndex cap = std::max<WordIndex>(START_VECTOR_CAPACITY, len);
                WordIndex* ptr = safe_malloc<WordIndex>(cap);
                extract_bits(ptr);
                free(bitset_ptr);
                vector_data.ptr = ptr;
                vector_data.capacity = cap;
                mode = VECTOR;
            }
        } else if (mode == VECTOR && len <= INLINE_SIZE) {
            WordIndex tmp[INLINE_SIZE] = {};
            memcpy(tmp, vector_data.ptr, len * sizeof(WordIndex));
            free(vector_data.ptr);
            memcpy(inline_data, tmp, len * sizeof(WordIndex));
            mode = INLINE;
        }
    }

    void insert_at_list(size_t pos, WordIndex value) {
        if (mode == INLINE) {
            if (len < INLINE_SIZE) {
                if (pos < len) {
                    memmove(inline_data + pos + 1, inline_data + pos, (len - pos) * sizeof(WordIndex));
                }
                inline_data[pos] = value;
                return;
            }
            upgrade_to_vector();
        }
        if (len < MAX_VECTOR_CAPACITY) {
            if (len >= vector_data.capacity) {
                grow_vector();
            }
            if (pos < len) {
                memmove(vector_data.ptr + pos + 1, vector_data.ptr + pos, (len - pos) * sizeof(WordIndex));
            }
            vector_data.ptr[pos] = value;
        } else {
            upgrade_to_bitset();
            bitset_ptr[value / 64] |= (uint64_t{1} << (value % 64));
        }
    }

public:
    Possible() = default;

    Possible(const Possible& other) : key(other.key), len(other.len), mode(other.mode) {
        if (mode == INLINE) {
            memcpy(inline_data, other.inline_data, other.len * sizeof(WordIndex));
        } else if (mode == VECTOR) {
            WordIndex cap = std::max<WordIndex>(START_VECTOR_CAPACITY, other.len);
            vector_data.ptr = safe_malloc<WordIndex>(cap);
            vector_data.capacity = cap;
            memcpy(vector_data.ptr, other.vector_data.ptr, other.len * sizeof(WordIndex));
        } else {
            bitset_ptr = safe_malloc<uint64_t>(BITSET_LEN);
            memcpy(bitset_ptr, other.bitset_ptr, BITSET_LEN * sizeof(uint64_t));
        }
    }

    Possible(Possible&& other) noexcept : key(other.key), len(other.len), mode(other.mode) {
        if (mode == INLINE) {
            memcpy(inline_data, other.inline_data, other.len * sizeof(WordIndex));
        } else if (mode == VECTOR) {
            vector_data = other.vector_data;
        } else {
            bitset_ptr = other.bitset_ptr;
        }
        other.key = 0;
        other.len = 0;
        other.mode = INLINE;
    }

    Possible& operator=(const Possible& other) {
        if (this == &other) {
            return *this;
        }
        if (mode == BITSET && other.mode == BITSET) {
            key = other.key;
            len = other.len;
            memcpy(bitset_ptr, other.bitset_ptr, BITSET_LEN * sizeof(uint64_t));
            return *this;
        }
        if (mode == VECTOR && other.mode == VECTOR && vector_data.capacity >= other.len) {
            key = other.key;
            len = other.len;
            memcpy(vector_data.ptr, other.vector_data.ptr, other.len * sizeof(WordIndex));
            return *this;
        }
        Possible tmp(other);
        *this = std::move(tmp);
        return *this;
    }

    Possible& operator=(Possible&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        clear();
        key = other.key;
        len = other.len;
        mode = other.mode;
        if (mode == INLINE) {
            memcpy(inline_data, other.inline_data, other.len * sizeof(WordIndex));
        } else if (mode == VECTOR) {
            vector_data = other.vector_data;
        } else {
            bitset_ptr = other.bitset_ptr;
        }
        other.key = 0;
        other.len = 0;
        other.mode = INLINE;
        return *this;
    }

    ~Possible() {
        if (mode == VECTOR) {
            free(vector_data.ptr);
        } else if (mode == BITSET) {
            free(bitset_ptr);
        }
    }

    class Iterator {
    public:
        using iterator_concept = std::forward_iterator_tag;
        using iterator_category = std::input_iterator_tag;
        using value_type = WordIndex;
        using difference_type = ptrdiff_t;
        using reference = WordIndex;

    private:
        struct BitsetState {
            const uint64_t* ptr;
            size_t word_idx;
            uint64_t mask;
        };

        union {
            const WordIndex* elem_ptr;
            BitsetState bs;
        };
        bool is_bitset = false;

        void advance_bitset() {
            while (++bs.word_idx < BITSET_LEN) {
                if (bs.ptr[bs.word_idx] != 0) {
                    bs.mask = bs.ptr[bs.word_idx];
                    return;
                }
            }
            bs.mask = 0;
        }

    public:
        Iterator() : elem_ptr(nullptr), is_bitset(false) {}

        explicit Iterator(const WordIndex* ptr) : elem_ptr(ptr), is_bitset(false) {}

        Iterator(const uint64_t* ptr, size_t start_word)
            : bs{ptr, start_word, 0}, is_bitset(true) {
            if (start_word < BITSET_LEN) {
                bs.mask = ptr[start_word];
                if (bs.mask == 0) {
                    advance_bitset();
                }
            }
        }

        value_type operator*() const {
            if (is_bitset) {
                return static_cast<WordIndex>(bs.word_idx * 64 + std::countr_zero(bs.mask));
            }
            return *elem_ptr;
        }

        Iterator& operator++() {
            if (is_bitset) {
                bs.mask &= (bs.mask - 1);
                if (bs.mask == 0) {
                    advance_bitset();
                }
            } else {
                ++elem_ptr;
            }
            return *this;
        }

        Iterator operator++(int) {
            Iterator tmp = *this;
            ++(*this);
            return tmp;
        }

        bool operator==(const Iterator& other) const {
            if (is_bitset != other.is_bitset) {
                return false;
            }
            if (is_bitset) {
                return bs.word_idx == other.bs.word_idx && bs.mask == other.bs.mask;
            }
            return elem_ptr == other.elem_ptr;
        }
    };

    Iterator begin() const {
        if (mode == INLINE) {
            return Iterator(inline_data);
        }
        if (mode == VECTOR) {
            return Iterator(vector_data.ptr);
        }
        return Iterator(bitset_ptr, 0);
    }

    Iterator end() const {
        if (mode == INLINE) {
            return Iterator(inline_data + len);
        }
        if (mode == VECTOR) {
            return Iterator(vector_data.ptr + len);
        }
        return Iterator(bitset_ptr, BITSET_LEN);
    }

    void clear() {
        if (mode == VECTOR) {
            free(vector_data.ptr);
        } else if (mode == BITSET) {
            free(bitset_ptr);
        }
        key = 0;
        len = 0;
        mode = INLINE;
    }

    bool has(WordIndex value) const {
        if (mode == INLINE) {
            for (WordIndex i = 0; i < len; i++) {
                if (inline_data[i] == value) {
                    return true;
                }
                if (inline_data[i] > value) {
                    return false;
                }
            }
            return false;
        }
        if (mode == VECTOR) {
            return std::binary_search(vector_data.ptr, vector_data.ptr + len, value);
        }
        return (bitset_ptr[value / 64] & (uint64_t{1} << (value % 64))) != 0;
    }

    void add(WordIndex value) {
        if (mode == INLINE) {
            size_t pos = 0;
            while (pos < len && inline_data[pos] < value) {
                pos++;
            }
            if (pos < len && inline_data[pos] == value) {
                return;
            }
            insert_at_list(pos, value);
        } else if (mode == VECTOR) {
            WordIndex* result = std::lower_bound(vector_data.ptr, vector_data.ptr + len, value);
            if (result != vector_data.ptr + len && *result == value) {
                return;
            }
            // Save index before insert_at_list() because realloc invalidates pointers.
            insert_at_list((size_t)(result - vector_data.ptr), value);
        } else {
            uint64_t mask = uint64_t{1} << (value % 64);
            size_t word = value / 64;
            if ((bitset_ptr[word] & mask) != 0) {
                return;
            }
            bitset_ptr[word] |= mask;
        }
        len++;
        key ^= solution_zobrist_keys[value];
    }

    // Fast O(1) amortized append when inserting strictly ascending unique WordIndex values
    // (such as partitioning solutions inside get_best_continuations).
    void add_sorted_unchecked(WordIndex value) {
        insert_at_list(len, value);
        len++;
        key ^= solution_zobrist_keys[value];
    }

    void fill() {
        clear();
        if constexpr (SOLUTION_COUNT <= MAX_VECTOR_CAPACITY) {
            for (WordIndex i = 0; i < SOLUTION_COUNT; i++) {
                add_sorted_unchecked(i);
            }
        } else {
            bitset_ptr = safe_malloc<uint64_t>(BITSET_LEN);
            for (size_t i = 0; i < BITSET_LEN; i++) {
                bitset_ptr[i] = UINT64_MAX;
            }
            constexpr int mod = SOLUTION_COUNT % 64;
            if constexpr (mod != 0) {
                bitset_ptr[BITSET_LEN - 1] = (uint64_t{1} << mod) - 1;
            }
            len = SOLUTION_COUNT;
            key = all_solutions_zobrist_key;
            mode = BITSET;
        }
    }

    bool operator==(const Possible& other) const {
        if (key != other.key || len != other.len) {
            return false;
        }
        if (mode == other.mode) {
            if (mode == INLINE) {
                return memcmp(inline_data, other.inline_data, len * sizeof(WordIndex)) == 0;
            }
            if (mode == VECTOR) {
                return memcmp(vector_data.ptr, other.vector_data.ptr, len * sizeof(WordIndex)) == 0;
            }
            return memcmp(bitset_ptr, other.bitset_ptr, BITSET_LEN * sizeof(uint64_t)) == 0;
        }
        for (WordIndex v : *this) {
            if (!other.has(v)) {
                return false;
            }
        }
        return true;
    }

    void constrain(WordIndex guess_i, Pattern target) {
        if (mode != BITSET) {
            WordIndex* arr = (mode == INLINE) ? inline_data : vector_data.ptr;
            WordIndex write = 0;
            for (WordIndex read = 0; read < len; read++) {
                WordIndex word = arr[read];
                if (target == get_pattern(guess_i, word)) {
                    arr[write++] = word;
                } else {
                    key ^= solution_zobrist_keys[word];
                }
            }
            len = write;
            maybe_downgrade();
            return;
        }
        for (size_t i = 0; i < BITSET_LEN; i++) {
            uint64_t mask = bitset_ptr[i];
            while (mask) {
                int bit = std::countr_zero(mask);
                WordIndex real_i = static_cast<WordIndex>(i * 64 + bit);
                if (target != get_pattern(guess_i, real_i)) {
                    bitset_ptr[i] &= ~(uint64_t{1} << bit);
                    len--;
                    key ^= solution_zobrist_keys[real_i];
                }
                mask &= (mask - 1);
            }
        }
        maybe_downgrade();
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
