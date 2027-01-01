
#include <stddef.h>
#include <stdint.h>
#include <ctype.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <iterator>
#include <chrono>
#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <unordered_map>

#include "base.cpp"
#include "params.cpp"


class Searcher {

public:

    struct Entry {
        WordIndex guess;
        double ev;
    };

    std::unordered_map<Possible, Entry> trans_tables[MAX_GUESSES + 1];

    unsigned long long int branches = 0;

    #define LOG true
    #define LOG_DEPTH 3
    private:
    int indent_level = 0;
    public:
    #if LOG
        #define indent() for (int i = 0; i < indent_level; i++) { printf("    "); }
        #define start_func() indent_level++
        #define end_func() indent_level--
        #define should_log() (indent_level < LOG_DEPTH)
    #else
        #define should_log() false
        #define indent()
        #define start_func()
        #define end_func()
    #endif

    struct BucketRef {
        double min_sum;
        uint16_t count;
        Pattern pattern;
    };

    std::vector<std::array<Possible, PATTERN_COUNT>> bucket_buffers = std::vector<std::array<Possible, PATTERN_COUNT>>(MAX_GUESSES);

    struct WordAndPattern {
        WordIndex word;
        Pattern pattern;
    };

    struct SortGuess {
        WordIndex word;
        uint64_t entropy;
        double min_total_ev;
    };

    std::vector<SortGuess> sort_buffers[MAX_GUESSES + 1];

    Searcher() {
        for (size_t i = 0; i < MAX_GUESSES + 1; i++) {
            sort_buffers[i].resize(GUESS_COUNT);
        }
    }

    double get_best_continuations(Possible& possible, WordIndex guess_i, int guess_number, double best_ev = MAX_EV) {
        branches++;
        if (possible.len == 0) {
            return 0.0;
        } else if (guess_number >= MAX_GUESSES) {
            return PER_GUESS_EVS[MAX_GUESSES];
        } else if (guess_number == MAX_GUESSES - 1) {
            const bool in_possible = (guess_i < SOLUTION_COUNT && possible.has(guess_i));
            const double non_green = possible.len - (in_possible ? 1 : 0);
            return PER_GUESS_EVS[guess_number] + (PER_GUESS_EVS[MAX_GUESSES] * non_green) / possible.len;
        } else if (guess_number == MAX_GUESSES - 2) {
            const bool in_possible = (guess_i < SOLUTION_COUNT && possible.has(guess_i));
            const double base_sum = possible.len * PER_GUESS_EVS[guess_number] + (possible.len - (in_possible ? 1 : 0)) * PER_GUESS_EVS[guess_number + 1];
            const double best_sum = best_ev * possible.len;
            if (base_sum >= best_sum) {
                return best_ev;
            }
            uint64_t seen[ceil_div<PatternUint>(PATTERN_COUNT, 64)] = {};
            int collisions = 0;
            for (WordIndex solution_i : possible) {
                PatternUint p = get_pattern(guess_i, solution_i);
                if (p == PATTERN_COUNT - 1) {
                    continue;
                }
                const uint64_t bit = uint64_t{1} << (p & 63);
                if (seen[p >> 6] & bit) {
                    collisions++;
                    if (base_sum + collisions * PER_GUESS_EVS[MAX_GUESSES] >= best_sum) {
                        return best_ev;
                    }
                } else {
                    seen[p >> 6] |= bit;
                }
            }
            return (base_sum + collisions * PER_GUESS_EVS[MAX_GUESSES]) / possible.len;
        }
        start_func();
        // initial lookup, record non-green words in solution_patterns
        uint16_t buckets[PATTERN_COUNT] = {};
        WordAndPattern solution_patterns[SOLUTION_COUNT];
        size_t solution_patterns_len = 0;
        bool is_terrible = true;
        Pattern prev = INVALID_PATTERN;
        for (WordIndex solution_i : possible) {
            Pattern pattern = get_pattern(guess_i, solution_i);
            buckets[pattern]++;
            if (pattern != ALL_GREENS_PATTERN) {
                solution_patterns[solution_patterns_len++] = {
                    .word = solution_i,
                    .pattern = pattern,
                };
            }
            if (is_terrible) {
                if (pattern == ALL_GREENS_PATTERN || (pattern != prev && prev != INVALID_PATTERN)) {
                    is_terrible = false;
                } else {
                    prev = pattern;
                }
            }
        }
        if (is_terrible) {
            end_func();
            return MAX_EV;
        }
        // lookahead for size-1 and size-2 buckets; remove them from the list
        double min_total_ev = PER_GUESS_EVS[guess_number];
        double total_ev = 0.0;
        BucketRef recorded_buckets[PATTERN_COUNT];
        size_t recorded_buckets_len = 0;
        for (PatternUint pattern_i = 0; pattern_i < PATTERN_COUNT - 1; pattern_i++) {
            uint16_t count = buckets[pattern_i];
            if (count == 0) {
                continue;
            } else if (count == 1) {
                double ev_sum = PER_GUESS_EVS[guess_number + 1];
                min_total_ev += ev_sum / possible.len;
                total_ev += ev_sum;
            } else if (count == 2) {
                double ev_sum = PER_GUESS_EVS[guess_number + 1] * 2.0 + PER_GUESS_EVS[guess_number + 2];
                min_total_ev += ev_sum / possible.len;
                total_ev += ev_sum;
            } else {
                double min_sum = (PER_GUESS_EVS[guess_number + 1] * count) + (PER_GUESS_EVS[guess_number + 2] * (count - 1));
                min_total_ev += min_sum / possible.len;
                recorded_buckets[recorded_buckets_len++] = {
                    .min_sum = min_sum,
                    .count = count,
                    .pattern = pattern_i,
                };
            }
            if (min_total_ev >= best_ev + 1e-9) {
                end_func();
                return min_total_ev;
            }
        }
        if (recorded_buckets_len == 0) {
            end_func();
            return PER_GUESS_EVS[guess_number] + (total_ev / possible.len);
        }
        // fill in next possibles
        if (recorded_buckets_len > 1) {
            std::sort(recorded_buckets, recorded_buckets + recorded_buckets_len, [](const BucketRef& x, const BucketRef& y) -> bool {
                return x.min_sum > y.min_sum;
            });
        }
        auto& next_possibles = bucket_buffers[guess_number];
        for (size_t i = 0; i < recorded_buckets_len; i++) {
            next_possibles[recorded_buckets[i].pattern].clear();
        }
        for (size_t i = 0; i < solution_patterns_len; i++) {
            Pattern pattern = solution_patterns[i].pattern;
            if (buckets[pattern] >= 3) {
                next_possibles[pattern].add(solution_patterns[i].word);
            }
        }
        for (size_t i = 0; i < recorded_buckets_len; i++) {
            const BucketRef& b = recorded_buckets[i];
            Pattern pattern(b.pattern);
            if (should_log()) {
                indent();
                printf("Running pattern ");
                pattern.print();
                printf(" -> ");
                if (indent_level + 1 < LOG_DEPTH) {
                    printf("\n");
                }
                fflush(stdout);
            }
            Possible& next_possible = next_possibles[b.pattern];
            double child_ev = get_best_guess(next_possible, guess_number + 1);
            double child_sum = child_ev * b.count;
            min_total_ev += (child_sum - b.min_sum) / possible.len;
            if (min_total_ev >= best_ev + 1e-9) {
                if (should_log() && !(indent_level + 1 < LOG_DEPTH)) {
                    printf("cannot be optimal, returning early\n");
                    fflush(stdout);
                }
                end_func();
                return min_total_ev;
            }
            total_ev += child_sum;
            if (should_log() && !(indent_level + 1 < LOG_DEPTH)) {
                auto& trans_table = trans_tables[guess_number + 1];
                auto cached = trans_table.find(next_possible);
                if (cached != trans_table.end()) {
                    printf("best guess: %s (ev = " EV_FORMAT ")\n", word_list[cached->second.guess], child_ev);
                    fflush(stdout);
                } else {
                    printf("ev = " EV_FORMAT "\n", child_ev);
                    fflush(stdout);
                }
            }
        }
        end_func();
        return PER_GUESS_EVS[guess_number] + (total_ev / possible.len);
    }

    SortGuess get_entropy_score(Possible& possible, WordIndex guess_i, int guess_number) {
        // zero initialized
        uint16_t buckets[PATTERN_COUNT] = {};
        for (WordIndex solution_i : possible) {
            buckets[get_pattern(guess_i, solution_i)]++;
        }
        uint64_t entropy = 0;
        double min_total_ev = PER_GUESS_EVS[guess_number];
        for (PatternUint i = 0; i < PATTERN_COUNT - 1; i++) {
            uint64_t count = buckets[i];
            entropy += count * count;
            if (count == 0) {
                continue;
            } else if (count == 1) {
                double ev_sum = PER_GUESS_EVS[guess_number + 1];
                min_total_ev += ev_sum / possible.len;
            } else if (count == 2) {
                double ev_sum = PER_GUESS_EVS[guess_number + 1] * 2.0 + PER_GUESS_EVS[guess_number + 2];
                min_total_ev += ev_sum / possible.len;
            } else {
                double min_sum = (PER_GUESS_EVS[guess_number + 1] * count) + (PER_GUESS_EVS[guess_number + 2] * (count - 1));
                min_total_ev += min_sum / possible.len;
            }
        }
        return {
            .word = guess_i,
            .entropy = entropy,
            .min_total_ev = min_total_ev,
        };
    }

    double get_best_guess(Possible& possible, int guess_number) {
        branches++;
        if (possible.len == 0) {
            return 0.0;
        } else if (guess_number >= MAX_GUESSES) {
            return PER_GUESS_EVS[MAX_GUESSES];
        } else if (possible.len == 1) {
            return PER_GUESS_EVS[guess_number];
        } else if (possible.len == 2) {
            return PER_GUESS_5050_EVS[guess_number];
        } else if (guess_number == MAX_GUESSES - 1) {
            return PER_GUESS_EVS[guess_number] + (PER_GUESS_EVS[MAX_GUESSES] * (possible.len - 1)) / possible.len;
        }
        start_func();
        auto& trans_table = trans_tables[guess_number];
        auto cached = trans_table.find(possible);
        if (cached != trans_table.end()) {
            end_func();
            return cached->second.ev;
        }
        Entry out;
        out.guess = 0;
        out.ev = MAX_EV;
        #define test_guess() \
            if (should_log()) { \
                indent(); \
                printf("Running guess '%s'\n", word_list[guess_i]); \
                fflush(stdout); \
            } \
            double ev = get_best_continuations(possible, guess_i, guess_number, out.ev); \
            if (ev < out.ev) { \
                if (should_log()) { \
                    indent(); \
                    printf("New best guess found (ev = " EV_FORMAT ")!\n", ev); \
                    fflush(stdout); \
                } \
                out.guess = guess_i; \
                out.ev = ev; \
            }
        if (possible.len < ENTROPY_SEARCH_SORT_THRESHOLD) {
            for (WordIndex guess_i : possible) {
                test_guess();
            }
            for (WordIndex guess_i = 0; guess_i < GUESS_COUNT; guess_i++) {
                if (guess_i < SOLUTION_COUNT && possible.has(guess_i)) {
                    continue;
                }
                test_guess();
            }
        } else {
            std::vector<SortGuess>& data = sort_buffers[guess_number];
            for (WordIndex i = 0; i < GUESS_COUNT; i++) {
                data[i] = get_entropy_score(possible, i, guess_number);
            }
            #define formula(x) (x.min_total_ev)
            std::ranges::sort(data, [](const SortGuess& x, const SortGuess& y) -> bool {
                return formula(x) < formula(y);
            });
            for (auto [guess_i, entropy, min_total_ev] : data) {
                if (min_total_ev > out.ev + 1e-9) {
                    continue;
                }
                test_guess();
            }
        }
        trans_table[possible] = out;
        end_func();
        return out.ev;
    }

    void print_tree_human(const Possible& possible, int guess_number, int indent = 0) const {
        if (possible.len == 0) {
            printf("(no possible solutions)\n");
        } else if (guess_number >= MAX_GUESSES) {
            printf("(lose, %zu remaining)\n", (size_t)possible.len);
        } else if (possible.len == 1) {
            Word word = word_list[*possible.begin()];
            if (indent == 0) {
                printf("%s (ev = " EV_FORMAT ") -> win\n", word, PER_GUESS_EVS[guess_number]);
            } else {
                printf("%s (win, ev = " EV_FORMAT ")\n", word, PER_GUESS_EVS[guess_number]);
            }
        } else if (possible.len == 2) {
            Word word1 = word_list[*possible.begin()];
            Word word2 = word_list[*std::next(possible.begin())];
            printf("%s or %s (50/50, ev = " EV_FORMAT ")\n", word1, word2, PER_GUESS_5050_EVS[guess_number]);
        } else if (guess_number == MAX_GUESSES - 1) {
            auto& trans_table = trans_tables[guess_number];
            auto cached = trans_table.find(possible);
            WordIndex guess_i = (cached != trans_table.end()) ? cached->second.guess : *possible.begin();
            bool in_possible = (guess_i < SOLUTION_COUNT && possible.has(guess_i));
            double non_green = possible.len - (in_possible ? 1 : 0);
            double ev = (cached != trans_table.end()) ? (cached->second.ev) : (PER_GUESS_EVS[guess_number] + (PER_GUESS_EVS[MAX_GUESSES] * non_green) / possible.len);
            printf("%s (%d/%zu win, ev = " EV_FORMAT ")\n", word_list[guess_i], in_possible ? 1 : 0, (size_t)possible.len, ev);
        } else {
            const auto& trans_table = trans_tables[guess_number];
            auto cached = trans_table.find(possible);
            if (cached == trans_table.end()) {
                printf("(not in trans table, %zu remaining)\n", (size_t)possible.len);
                return;
            }
            const Entry& entry = cached->second;
            WordIndex guess_i = entry.guess;
            printf("%s (ev = " EV_FORMAT ")\n", word_list[guess_i], entry.ev);
            uint16_t buckets[PATTERN_COUNT] = {};
            for (WordIndex solution_i : possible) {
                buckets[get_pattern(guess_i, solution_i)]++;
            }
            for (PatternUint i = 0; i < PATTERN_COUNT; ++i) {
                if (buckets[i] == 0) {
                    continue;
                }
                Pattern pattern = Pattern(i);
                printf("%*s", (indent + 1) * 4, "");
                pattern.print();
                printf(" -> ");
                if (pattern == ALL_GREENS_PATTERN) {
                    printf("win\n");
                } else {
                    Possible next_possible = possible;
                    next_possible.constrain(guess_i, pattern);
                    print_tree_human(next_possible, guess_number + 1, indent + 1);
                }
            }
        }
    }

    void _print_tree_iwbtwb(const Possible& possible, int guess_number) const {
        if (possible.len == 0) {
            printf("undefined");
        } else if (guess_number >= MAX_GUESSES) {
            printf("undefined");
        } else if (possible.len == 1) {
            printf("\"%s\"", word_list[*possible.begin()]);
        } else if (possible.len == 2) {
            Word word1 = word_list[*possible.begin()];
            Word word2 = word_list[*std::next(possible.begin())];
            printf("{\"guess\":\"%s\",\"ev\":%.17g,\"map\":{\"22222\":\"%s\",\"%s\":\"%s\"}}", word1, PER_GUESS_5050_EVS[guess_number], word1, iwbtwb_string_patterns[get_pattern_slow(word1, word2)], word2);
        } else {
            const auto& trans_table = trans_tables[guess_number];
            auto cached = trans_table.find(possible);
            if (cached == trans_table.end()) {
                printf("undefined");
                return;
            }
            const Entry& entry = cached->second;
            WordIndex guess_i = entry.guess;
            printf("{\"guess\":\"%s\",\"ev\":%.17g,\"map\":{", word_list[guess_i], entry.ev);
            uint16_t buckets[PATTERN_COUNT] = {};
            for (WordIndex solution_i : possible) {
                buckets[get_pattern(guess_i, solution_i)]++;
            }
            for (PatternUint i = 0; i < PATTERN_COUNT; ++i) {
                if (buckets[i] == 0) {
                    continue;
                }
                Pattern pattern = Pattern(i);
                printf("\"%s\":", iwbtwb_string_patterns[pattern]);
                if (pattern == ALL_GREENS_PATTERN) {
                    printf("\"%s\"", word_list[guess_i]);
                } else {
                    Possible next_possible = possible;
                    next_possible.constrain(guess_i, pattern);
                    _print_tree_iwbtwb(next_possible, guess_number + 1);
                }
                printf(",");
            }
            printf("}}");
        }
    }

    void print_tree_iwbtwb(const Possible& possible, int guess_number) {
        printf("export default ");
        _print_tree_iwbtwb(possible, guess_number);
        printf("\n");
    }

};


double get_time() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

#define run_search(...) ([&]() -> double { \
        printf("Searching\n"); \
        double start_time = get_time(); \
        double out = __VA_ARGS__; \
        double end_time = get_time(); \
        printf("\n\nSearch complete in %.6f seconds, %llu branches\n", end_time - start_time, searcher.branches); \
        return out; \
    })()

WordIndex get_word_index(Word word) {
    auto value = word_list.index_of(word);
    if (!value.has_value()) {
        error("Invalid guess: %s\n", word);
    }
    return value.value();
}

int mode_tree(Searcher& searcher, Possible& possible, int argc, char** argv) {
    if (argc != 1) {
        error("Expected exactly 1 argument for tree mode, got %i\n", argc);
    }
    Word word = argv[0];
    WordIndex guess_i = get_word_index(word);
    int guess_number = 0;
    double ev = run_search(searcher.get_best_continuations(possible, guess_i, guess_number, MAX_EV));
    Searcher::Entry entry;
    entry.guess = guess_i;
    entry.ev = ev;
    searcher.trans_tables[guess_number][possible] = entry;
    return guess_number;
}

int mode_best(Searcher& searcher, Possible& possible, int argc, char** argv) {
    int guess_number = 0;
    for (int i = 0; i < argc; i++) {
        // zero initialized
        char word[WORD_LENGTH + 1] = {};
        char pattern_text[WORD_LENGTH + 1] = {};
        #define str_impl(x) #x
        #define str(x) str_impl(x)
        int items_read = sscanf(argv[i], "%" str(MACRO_WORD_LENGTH) "[^/]/%" str(MACRO_WORD_LENGTH) "s", word, pattern_text);
        if (items_read != 2) {
            error("Invalid word/pattern pair for best mode: '%s' (should be like salet/gybbb, b = gray, y = yellow, g = green)\n", argv[i]);
        }
        // strlen is safe here
        if (word[WORD_LENGTH] != '\0' || strlen(word) != WORD_LENGTH) {
            error("Invalid word/pattern pair for best mode: '%s' (should be like salet/gybbb, b = gray, y = yellow, g = green)", argv[i]);
        }
        for (int i = 0; i < WORD_LENGTH; i++) {
            word[i] = tolower(word[i]);
        }
        WordIndex guess_i = get_word_index(word);
        Pattern pattern = Pattern::parse(pattern_text);
        possible.constrain(guess_i, pattern);
        guess_number++;
    }
    printf("%zu possible solutions\n", (size_t)possible.len);
    run_search(searcher.get_best_guess(possible, guess_number));
    return guess_number;
}

std::unordered_map<std::string, int(*)(Searcher&, Possible&, int, char**)> modes = {
    {"tree", &mode_tree},
    {"best", &mode_best},
};

int main(int argc, char** argv) {
    load_word_lists();
    precompute_patterns();
    Searcher searcher = Searcher();
    Possible possible = Possible();
    possible.fill();
    if (argc < 2) {
        error("Expected 1 or more arguments, got %i", argc - 1);
    }
    char* cmd = argv[1];
    auto value = modes.find(std::string(cmd));
    if (value == modes.end()) {
        error("Invalid command: '%s'", cmd);
    }
    argc -= 2;
    argv += 2;
    int guess_number = (*value->second)(searcher, possible, argc, argv);
    printf("\nTree:\n");
    // searcher.print_tree_human(possible, guess_number);
    searcher.print_tree_iwbtwb(possible, guess_number);
}
