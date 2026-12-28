
#include <cmath>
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

private:

    static inline int indent_level;

    void print(bool recursive) const {
        if (!recursive) {
            indent_level = 0;
        }
        printf("%s (ev = %.3f)\n", guess, ev);
        indent_level++;
        for (const auto& [pattern, child] : data) {
            printf("%*s", indent_level * 4, "");
            pattern.print();
            if (child == nullptr) {
                printf(" -> win\n");
            } else {
                printf(" -> ");
                child->print(true);
            }
        }
        indent_level--;
    }

public:

    Word guess;
    double ev = INFINITY;

    // values can be null pointers
    // if the game terminates there
    std::unordered_map<Pattern, Node*> data;

    void print() {
        print(false);
    }

};

const Node EMPTY_NODE = {
    .guess = "aaaaa",
    .ev = INFINITY,
    .data = std::unordered_map<Pattern, Node*>(),
};


class Searcher {

public:

    std::unordered_map<Possible, Node> trans_tables[MAX_GUESSES + 1];

    #define LOG true
    #define LOG_SWAP false
    #define LOG_DEPTH 1

    #if LOG
        private:
        int indent_level = 0;
        public:
        #define indent1() for (int i = 0; i < indent_level; i++) printf("    ")
        #define indent2() indent1()
        #define start_func() indent_level++
        #define end_func() indent_level--
        #if !LOG_SWAP
            #define log1 guess_number < LOG_DEPTH
            #define log2 guess_number <= LOG_DEPTH
        #else
            #define log1 guess_number < LOG_DEPTH
            #define log2 guess_number < LOG_DEPTH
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
        static uint16_t buckets[PATTERN_COUNT];
        memset(buckets, 0, sizeof(buckets));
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
                printf("\n");
                fflush(stdout);
            }
            if (pattern == ALL_GREENS_PATTERN) {
                out.data[pattern] = nullptr;
                continue;
            }
            Possible next_possible = possible;
            next_possible.constrain(guess_i, pattern);
            if (next_possible.count == possible.count) {
                out.ev = INFINITY;
                end_func();
                return out;
            }
            Node* child = search(next_possible, guess_number + 1);
            out.data[pattern] = child;
            out.ev += (count * child->ev) / possible.count;
            if (out.ev >= best_ev) {
                end_func();
                return out;
            }
        }
        end_func();
        return out;
    }

    Node search(Possible& possible, size_t guess_i, int guess_number) {
        return search(possible, guess_i, guess_number, INFINITY);
    }

    Node* search(Possible& possible, int guess_number) {
        auto& trans_table = trans_tables[guess_number];
        start_func();
        // this is getting triggered
        // assert(possible.count > 0);
        auto cached = trans_table.find(possible);
        if (cached != trans_table.end()) {
            end_func();
            return &cached->second;
        }
        Node out;
        if (possible.count == 1) {
            out.guess = all_solutions[possible.get_first()];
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
                        printf("New best guess found!\n");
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
        // size_t guess_i = all_guesses.index_of("crane");
        // Node tree = searcher.search(possible, guess_i, 0);
    // best continuations
        possible.constrain_slow("salet", Pattern(190));
        printf("%zu possible solutions:\n", possible.count);
        for (size_t i : possible) {
            printf("    %s\n", all_solutions[i]);
        }
        Node& tree = *searcher.search(possible, 1);
    printf("\nTree:\n");
    tree.print();
}
