
#include <cmath>
#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <unordered_map>
#include <map>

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

    std::unordered_map<Possible, Node> trans_table;

    #define LOG true
    #define LOG_SWAP false
    #define LOG_MAX 1

    #if LOG
        private:
        int indent_level = 0;
        public:
        #define indent1() for (int i = 0; i < indent_level; i++) printf("    ")
        #define indent2() indent1()
        #define start_func() indent_level++
        #define end_func() indent_level--
        #if !LOG_SWAP
            #define log1 guess_number < LOG_MAX
            #define log2 guess_number <= LOG_MAX
        #else
            #define log1 guess_number < LOG_MAX
            #define log2 guess_number < LOG_MAX
        #endif
    #else
        #define log1 false
        #define log2 false
        #define indent1()
        #define indent2()
        #define start_func()
        #define end_func()
    #endif

    Node search(Possible& possible, Word guess, int guess_number) {
        start_func();
        Node out;
        out.guess = guess;
        if (guess_number >= MAX_GUESSES) {
            out.ev = INFINITY;
            end_func();
            return out;
        }
        std::map<Pattern, size_t> buckets;
        // std::unordered_map<Pattern, size_t> buckets;
        for (size_t j : possible) {
            buckets[get_pattern(guess, all_solutions[j])]++;
        }
        // impossible case (hopefully)
        if (buckets.size() == 1 && !buckets.contains(ALL_GREENS_PATTERN)) {
            out.ev = INFINITY;
            end_func();
            return out;
        }
        // get expected value
        double total_ev = 0.0;
        for (const auto& [pattern, bucket_size] : buckets) {
            if (log1) {
                indent1();
                printf("Testing pattern ");
                pattern.print();
                printf("\n");
                fflush(stdout);
            }
            if (pattern == ALL_GREENS_PATTERN) {
                out.data[pattern] = nullptr;
                continue;
            }
            Possible next_possible = possible;
            next_possible.constrain(guess, pattern);
            assert(next_possible.count < possible.count);
            Node* child = search(next_possible, guess_number + 1);
            out.data[pattern] = child;
            total_ev += static_cast<double>(bucket_size) * child->ev;
        }
        out.ev = (total_ev / possible.count) + 1.0;
        end_func();
        return out;
    }

    Node* search(Possible& possible, int guess_number) {
        start_func();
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
                Word guess = all_guesses[i];
                if (log2) {
                    indent2();
                    printf("Testing guess '%s'\n", guess);
                    fflush(stdout);
                }
                Node value = search(possible, guess, guess_number);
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
    Searcher searcher;
    Possible possible = Possible();
    printf("Searching\n");
    // full tree of word
        Node tree = searcher.search(possible, "crane", 0);
    // best continuations
        // possible.constrain("salet", Pattern(0b10'01'00'00'00));
        // printf("%zu possible answers\n", possible.count);
        // Node& tree = *searcher.search(possible, 1);
    printf("\nTree:\n");
    tree.print();
}
