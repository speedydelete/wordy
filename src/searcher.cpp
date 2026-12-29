
#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <iterator>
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

    #define LOG true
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

    double search(Possible& possible, WordIndex guess_i, int guess_number, double best_ev = INFINITY) {
        start_func();
        double ev = PER_GUESS_EVS[guess_number];
        if (guess_number >= MAX_GUESSES) {
            end_func();
            return ev;
        }
        // zero initialized
        uint16_t buckets[PATTERN_COUNT] = {};
        // a "terrible guess" is one where you have only 1 nonzero bucket that isn't all greens
        // we look for them here for speed and because they break later code
        bool is_terrible = true;
        Pattern prev = INVALID_PATTERN;
        for (WordIndex solution_i : possible) {
            Pattern pattern = get_pattern_guess_solution(guess_i, solution_i);
            buckets[pattern.value]++;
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
        // get expected value
        for (PatternUint i = 0; i < PATTERN_COUNT; i++) {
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
                if (guess_number != LOG_DEPTH - 1) {
                    printf("\n");
                }
                fflush(stdout);
            }
            if (pattern == ALL_GREENS_PATTERN) {
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("win\n");
                    fflush(stdout);
                }
                continue;
            }
            Possible next_possible = possible;
            next_possible.constrain(guess_i, pattern);
            double child_ev = search(next_possible, guess_number + 1);
            ev += child_ev * ((double)count / possible.count);
            if (ev >= best_ev) {
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("cannot be optimal, returning early\n");
                    fflush(stdout);
                }
                end_func();
                return ev;
            }
            if (log1 && guess_number == LOG_DEPTH - 1) {
                printf("ev = %.3f\n", child_ev);
                fflush(stdout);
            }
        }
        end_func();
        return ev;
    }

    double search(Possible& possible, int guess_number) {
        if (guess_number >= MAX_GUESSES) {
            return PER_GUESS_EVS[MAX_GUESSES];
        }
        start_func();
        if (possible.count == 1) {
            end_func();
            return PER_GUESS_EVS[guess_number];
        } else if (possible.count == 2) {
            end_func();
            return PER_GUESS_EVS[guess_number] + (PER_GUESS_EVS[guess_number + 1] / 2);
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
            for (WordIndex i = 0; i < guesses.size(); i++) {
                if (log2) {
                    indent2();
                    printf("Running guess '%s'\n", guesses[i]);
                    fflush(stdout);
                }
                double ev = search(possible, i, guess_number, out.ev);
                if (ev < out.ev) {
                    if (log2) {
                        indent2();
                        printf("New best guess found (ev = %.3f)!\n", ev);
                        fflush(stdout);
                    }
                    out.guess = i;
                    out.ev = ev;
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
            return;
        }
        if (guess_number >= MAX_GUESSES) {
            printf("(lose, %u remaining)\n", static_cast<unsigned>(possible.count));
            return;
        }
        if (possible.count == 1) {
            WordIndex word = *possible.begin();
            if (indent == 0) {
                printf("%s (ev = 1.000) -> win\n", solutions[word]);
            } else {
                printf("%s (win)\n", solutions[word]);
            }
            return;
        }
        if (possible.count == 2) {
            auto it = possible.begin();
            WordIndex word1 = *it;
            WordIndex word2 = *std::next(it);
            if (guess_number + 1 >= MAX_GUESSES) {
                printf("%s or %s (lose, unsolvable)\n", solutions[word1], solutions[word2]);
            } else {
                printf("%s or %s (50/50, ev = 1.500)\n", solutions[word1], solutions[word2]);
            }
            return;
        }
        if (guess_number == MAX_GUESSES - 1) {
            printf("(lose, %u remaining)\n", static_cast<unsigned>(possible.count));
            return;
        }
        const auto& trans_table = trans_tables[guess_number];
        auto cached = trans_table.find(possible);
        if (cached == trans_table.end()) {
            printf("(not in transposition table, %u remaining)\n", static_cast<unsigned>(possible.count));
            return;
        }
        const Entry& entry = cached->second;
        WordIndex guess_i = entry.guess;
        printf("%s (ev = %.3f)\n", guesses[guess_i], entry.ev);
        uint16_t buckets[PATTERN_COUNT] = {};
        for (WordIndex solution_i : possible) {
            buckets[get_pattern_guess_solution(guess_i, solution_i).value]++;
        }
        for (PatternUint p = 0; p < PATTERN_COUNT; p++) {
            if (buckets[p] == 0) {
                continue;
            }
            Pattern pattern(p);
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

};


int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    load_word_lists();
    precompute_patterns();
    Searcher searcher;
    Possible possible = Possible();
    // full tree of word
        // WordIndex guess_i = guesses.index_of("crane");
        // const Node tree = searcher.search(possible, guess_i, 0);
    // best continuations
        possible.constrain_slow("salet", Pattern(189));
        int guess_number = 1;
    printf("%zu possible solutions\n", (size_t)possible.count);
    printf("Searching\n");
    searcher.search(possible, guess_number);
    printf("\nTree:\n");
    searcher.print_tree(possible, guess_number);
}
