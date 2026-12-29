
#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <unordered_map>

#include "base.cpp"
#include "params.cpp"


class Node {

public:

    static inline int indent_level;

    Word guess;
    double ev = INFINITY;

    // values can be null pointers
    // if the game terminates there
    std::unordered_map<Pattern, const Node*> data;

    void print(bool recursive) const {
        if (!recursive) {
            indent_level = 0;
        }
        printf("%s (ev = %.3f)", guess, ev);
        if (data.size() == 1 && data.contains(ALL_GREENS_PATTERN)) {
            printf(" -> win\n");
        } else {
            printf("\n");
            indent_level++;
            for (const auto& [pattern, child] : data) {
                printf("%*s", indent_level * 4, "");
                pattern.print();
                if (child == nullptr) {
                    printf(" -> win\n");
                } else {
                    if (child->data.size() == 1 && child->data.contains(ALL_GREENS_PATTERN)) {
                        printf(" -> %s (garunteed win)\n", child->guess);
                    } else if (child->data.size() == 2 && child->data.contains(ALL_GREENS_PATTERN)) {
                        const Node* other = nullptr;
                        for (const auto& [pattern, child2] : child->data) {
                            if (child2 != nullptr) {
                                other = child2;
                                break;
                            }
                        }
                        printf(" -> %s or %s (50/50)\n", child->guess, other->guess);
                    } else {
                        printf(" -> ");
                        child->print(true);
                    }
                }
            }
            indent_level--;
        }
    }

    void print() const {
        print(false);
    }

};

const Node LOSE_NODE = {
    .guess = "(lose)",
    .ev = INFINITY,
    .data = std::unordered_map<Pattern, const Node*>(),
};


class Searcher {

public:

    std::unordered_map<Possible, Node> trans_tables[MAX_GUESSES + 1];

    #define LOG true
    #define LOG_SWAP true
    #define LOG_DEPTH 2

    #if LOG
        private:
        int indent_level = 0;
        public:
        #define indent1() for (int i = 0; i < indent_level; i++) printf("    ")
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

    Node search(Possible& possible, size_t guess_i, int guess_number, double best_ev) {
        start_func();
        Node out;
        out.guess = all_guesses[guess_i];
        out.ev = INFINITY;
        if (guess_number >= MAX_GUESSES) {
            out.ev = INFINITY;
            end_func();
            return out;
        }
        // zero initialized
        uint16_t buckets[PATTERN_COUNT] = {};
        for (size_t solution_i : possible) {
            buckets[get_pattern(guess_i, solution_i).value]++;
        }
        // get expected value
        out.ev = 1.0;
        for (size_t i = 0; i < PATTERN_COUNT; i++) {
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
                out.data[pattern] = nullptr;
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("win\n");
                    fflush(stdout);
                }
                continue;
            }
            Possible next_possible = possible;
            next_possible.constrain(guess_i, pattern);
            if (next_possible.count == possible.count) {
                out.ev = INFINITY;
                end_func();
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("terrible guess, returning early\n");
                    fflush(stdout);
                }
                return out;
            }
            const Node* child = search(next_possible, guess_number + 1);
            out.data[pattern] = child;
            out.ev += child->ev * ((double)count / possible.count);
            if (out.ev >= best_ev) {
                end_func();
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("cannot be optimal, returning early\n");
                    fflush(stdout);
                }
                return out;
            }
            if (log1 && guess_number == LOG_DEPTH - 1) {
                printf("best guess: %s (ev = %.3f)\n", child->guess, child->ev);
                fflush(stdout);
            }
        }
        end_func();
        return out;
    }

    Node search(Possible& possible, size_t guess_i, int guess_number) {
        return search(possible, guess_i, guess_number, INFINITY);
    }

    const Node* search(Possible& possible, int guess_number) {
        if (guess_number >= MAX_GUESSES) {
            return &LOSE_NODE;
        }
        auto& trans_table = trans_tables[guess_number];
        start_func();
        auto cached = trans_table.find(possible);
        if (cached != trans_table.end()) {
            end_func();
            return &cached->second;
        }
        Node out;
        if (possible.count == 1) {
            out.guess = all_solutions[*possible.begin()];
            out.ev = 1.0;
            out.data[ALL_GREENS_PATTERN] = nullptr;
        } else {
            out.ev = INFINITY;
            for (size_t i = 0; i < all_guesses.size(); i++) {
                if (log2) {
                    indent2();
                    printf("Running guess '%s'\n", all_guesses[i]);
                    fflush(stdout);
                }
                Node value = search(possible, i, guess_number, out.ev);
                if (value.ev < out.ev) {
                    if (log2) {
                        indent2();
                        printf("New best guess found (ev = %.3f)!\n", value.ev);
                        fflush(stdout);
                    }
                    out = value;
                }
            }
        }
        end_func();
        // store the node in the transposition table
        trans_table[possible] = out;
        return &trans_table.at(possible);
    }

};


int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    load_word_lists();
    precompute_patterns();
    Searcher searcher;
    Possible possible = Possible();
    printf("Searching\n");
    // full tree of word
        size_t guess_i = all_guesses.index_of("crane");
        const Node tree = searcher.search(possible, guess_i, 0);
    // best continuations
        // possible.constrain_slow("salet", Pattern(189));
        // printf("%zu possible solutions:", possible.count);
        // for (size_t i : possible) {
        //     printf(" %s", all_solutions[i]);
        // }
        // printf("\n");
        // const Node& tree = *searcher.search(possible, 1);
    printf("\nTree:\n");
    tree.print();
}
