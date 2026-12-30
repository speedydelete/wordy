
#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <iterator>
#include <algorithm>
#include <array>
#include <vector>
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

    uint64_t branches = 0;

    #define LOG false
    #define LOG_SWAP true
    #define LOG_DEPTH 2

    #if LOG
        private:
        int indent_level = 0;
        public:
        #define indent1() for (int i = 0; i < indent_level; i++) { printf("    "); }
        #define indent2() indent1()
        #define start_func() indent_level++
        #define end_func() indent_level--
        #if !LOG_SWAP
            #define log1 (guess_number < LOG_DEPTH)
            #define log2 (guess_number <= LOG_DEPTH)
        #else
            #define log1 (guess_number < LOG_DEPTH)
            #define log2 (guess_number < LOG_DEPTH)
        #endif
    #else
        #define log1 false
        #define log2 false
        #define indent1()
        #define indent2()
        #define start_func()
        #define end_func()
    #endif

    struct SortGuess {
        WordIndex word;
        double score;
    };

    std::vector<std::array<Possible, PATTERN_COUNT>> bucket_buffers = std::vector<std::array<Possible, PATTERN_COUNT>>(MAX_GUESSES);

    std::vector<SortGuess> sort_buffers[MAX_GUESSES + 1];

    Searcher() {
        for (size_t i = 0; i < MAX_GUESSES + 1; i++) {
            sort_buffers[i].resize(guesses.size());
        }
    }

    double search(Possible& possible, WordIndex guess_i, int guess_number, double best_ev = INFINITY) {
        start_func();
        if (guess_number >= MAX_GUESSES) {
            end_func();
            return PER_GUESS_EVS[guess_number];
        }

        uint16_t buckets[PATTERN_COUNT] = {};
        WordIndex sol_buf[SOLUTION_COUNT];
        PatternUint pat_buf[SOLUTION_COUNT];
        size_t saved = 0;

        bool is_terrible = true;
        Pattern prev = INVALID_PATTERN;
        for (WordIndex solution_i : possible) {
            Pattern pattern = get_pattern(guess_i, solution_i);
            buckets[pattern.value]++;
            if (pattern != ALL_GREENS_PATTERN) {
                sol_buf[saved] = solution_i;
                pat_buf[saved] = pattern.value;
                saved++;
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
            return INFINITY;
        }
        double min_total_ev = PER_GUESS_EVS[guess_number];
        for (int i = 0; i < PATTERN_COUNT; i++) {
            uint16_t count = buckets[i];
            if (count > 0 && Pattern(i) != ALL_GREENS_PATTERN) {
                min_total_ev += PER_GUESS_EVS[guess_number + 1] * ((double)count / possible.count);
                if (min_total_ev >= best_ev) {
                    end_func();
                    return min_total_ev;
                }
            }
        }
        auto& next_possibles = bucket_buffers[guess_number];
        for (PatternUint p = 0; p < PATTERN_COUNT - 1; p++) {
            if (buckets[p] > 0) {
                next_possibles[p].clear_empty();
            }
        }
        for (size_t k = 0; k < saved; k++) {
            next_possibles[pat_buf[k]].add(sol_buf[k]);
        }
        double total_ev = 0;
        for (PatternUint i = 0; i < PATTERN_COUNT - 1; i++) {
            uint16_t count = buckets[i];
            if (count == 0) {
                continue;
            }
            Pattern pattern = Pattern(i);
            if (log1) {
                indent1();
                printf("Running pattern ");
                pattern.print();
                printf(" -> ");
                if (guess_number + 1 < LOG_DEPTH + !LOG_SWAP) {
                    printf("\n");
                }
                fflush(stdout);
            }
            Possible& next_possible = next_possibles[i];
            double child_ev = search(next_possible, guess_number + 1);
            min_total_ev += (child_ev - PER_GUESS_EVS[guess_number + 1]) * ((double)count / possible.count);
            if (min_total_ev >= best_ev) {
                if (log1 && !(guess_number + 1 < LOG_DEPTH + !LOG_SWAP)) {
                    printf("cannot be optimal, returning early\n");
                    fflush(stdout);
                }
                end_func();
                return min_total_ev;
            }
            total_ev += child_ev * count;
            if (log1 && !(guess_number + 1 < LOG_DEPTH + !LOG_SWAP)) {
                printf("ev = %.3f\n", child_ev);
                fflush(stdout);
            }
        }
        end_func();
        return PER_GUESS_EVS[guess_number] + (total_ev / possible.count);
    }

    double get_entropy_score(Possible& possible, WordIndex guess_i) {
        // zero initialized
        uint16_t buckets[PATTERN_COUNT] = {};
        for (WordIndex solution_i : possible) {
            buckets[get_pattern(guess_i, solution_i).value]++;
        }
        uint64_t sum = 0;
        for (PatternUint i = 0; i < PATTERN_COUNT - 1; i++) {
            uint64_t c = buckets[i];
            sum += c * c;
        }
        return sum;
    }

    double search(Possible& possible, int guess_number) {
        branches++;
        if (guess_number >= MAX_GUESSES) {
            return PER_GUESS_EVS[MAX_GUESSES];
        }
        start_func();
        if (possible.count == 1) {
            end_func();
            return PER_GUESS_EVS[guess_number];
        } else if (possible.count == 2) {
            end_func();
            return PER_GUESS_5050_EVS[guess_number];
        } else {
            auto& trans_table = trans_tables[guess_number];
            auto cached = trans_table.find(possible);
            if (cached != trans_table.end()) {
                end_func();
                return cached->second.ev;
            }
            Entry out;
            out.guess = 0;
            out.ev = INFINITY;
            #define test_guess() \
                if (log2) { \
                    indent2(); \
                    printf("Running guess '%s'\n", guesses[i]); \
                    fflush(stdout); \
                } \
                double ev = search(possible, i, guess_number, out.ev); \
                if (ev < out.ev) { \
                    if (log2) { \
                        indent2(); \
                        printf("New best guess found (ev = %.3f)!\n", ev); \
                        fflush(stdout); \
                    } \
                    out.guess = i; \
                    out.ev = ev; \
                }
            if (possible.count < ENTROPY_SEARCH_SORT_THRESHOLD) {
                for (WordIndex i : possible) {
                    test_guess();
                }
                for (WordIndex i = 0; i < guesses.size(); i++) {
                    if (i < SOLUTION_COUNT && possible[i]) {
                        continue;
                    }
                    test_guess();
                }
            } else {
                std::vector<SortGuess>& data = sort_buffers[guess_number];
                for (WordIndex i = 0; i < guesses.size(); i++) {
                    data[i].word = i;
                    data[i].score = get_entropy_score(possible, i);
                }
                std::sort(data.begin(), data.end(), [](const SortGuess& x, const SortGuess& y) -> bool {
                    return x.score < y.score;
                });
                for (auto [i, _] : data) {
                    
                    test_guess();
                }
            }
            trans_table[possible] = out;
            end_func();
            return out.ev;
        }
    }

    void print_tree(const Possible& possible, int guess_number, int indent = 0) const {
        if (possible.count == 0) {
            printf("(no possible solutions)\n");
        } else if (guess_number >= MAX_GUESSES) {
            printf("(lose, %zu remaining)\n", (size_t)possible.count);
        } else if (possible.count == 1) {
            Word word = solutions[*possible.begin()];
            if (indent == 0) {
                printf("%s (ev = %.3f) -> win\n", word, PER_GUESS_EVS[guess_number]);
            } else {
                printf("%s (win, ev = %.3f)\n", word, PER_GUESS_EVS[guess_number]);
            }
        } else if (possible.count == 2) {
            Word word1 = solutions[*possible.begin()];
            Word word2 = solutions[*std::next(possible.begin())];
            printf("%s or %s (50/50, ev = %.3f)\n", word1, word2, PER_GUESS_5050_EVS[guess_number]);
        } else {
            const auto& trans_table = trans_tables[guess_number];
            auto cached = trans_table.find(possible);
            if (cached == trans_table.end()) {
                printf("(not in trans table, %zu remaining)\n", (size_t)possible.count);
                return;
            }
            const Entry& entry = cached->second;
            WordIndex guess_i = entry.guess;
            printf("%s (ev = %.3f)\n", guesses[guess_i], entry.ev);
            uint16_t buckets[PATTERN_COUNT] = {};
            for (WordIndex solution_i : possible) {
                buckets[get_pattern(guess_i, solution_i).value]++;
            }
            for (PatternUint i = 0; i < PATTERN_COUNT; i++) {
                if (buckets[i] == 0) {
                    continue;
                }
                Pattern pattern = Pattern(i);
                printf("%*s", (indent + 1) * 4, "");
                pattern.print();
                printf(" -> ");
                if (pattern == ALL_GREENS_PATTERN) {
                    printf("win\n");
                    continue;
                }
                Possible next_possible = possible;
                next_possible.constrain(guess_i, pattern);
                print_tree(next_possible, guess_number + 1, indent + 1);
            }
        }
    }

};


int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    load_word_lists();
    precompute_patterns();
    Searcher searcher = Searcher();
    Possible possible = Possible();
    // full tree of word
        // WordIndex guess_i = guesses.index_of("crane");
        // int guess_number = 0;
        // #define run searcher.search(possible, guess_i, guess_number);
    // best continuations
        possible.constrain_slow("salet", Pattern(189));
        int guess_number = 1;
        #define run searcher.search(possible, guess_number);
    printf("%zu possible solutions\n", (size_t)possible.count);
    printf("Searching\n");
    run;
    printf("\nSearch complete, %llu branches\n", (unsigned long long int)searcher.branches);
    printf("\nTree:\n");
    searcher.print_tree(possible, guess_number);
}
