
#include <stddef.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <iterator>
#include <utility>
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
                        printf(" -> %s (win)\n", child->guess);
                    } else if (child->data.size() == 2 && child->data.contains(ALL_GREENS_PATTERN)) {
                        const Node* other = nullptr;
                        for (const auto& [pattern, child2] : child->data) {
                            if (child2 != nullptr) {
                                // verify it's a true 50/50
                                if (child2->data.size() == 1 && child2->data.contains(ALL_GREENS_PATTERN)) {
                                    other = child2;
                                    break;
                                }
                            }
                        }
                        if (other == nullptr) {
                            // this happens if it's not a true 50/50
                            printf(" -> ");
                            child->print(true);
                        } else {
                            printf(" -> %s or %s (50/50)\n", child->guess, other->guess);
                        }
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
    .ev = PER_GUESS_EVS[MAX_GUESSES],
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

    Node search(Possible& possible, WordIndex guess_i, int guess_number, double best_ev) {
        start_func();
        Node out;
        out.guess = guesses[guess_i];
        out.ev = PER_GUESS_EVS[guess_number];
        if (guess_number >= MAX_GUESSES) {
            end_func();
            return out;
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
            out.ev = INFINITY;
            end_func();
            return out;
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
                out.data[pattern] = nullptr;
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("win\n");
                    fflush(stdout);
                }
                continue;
            }
            Possible next_possible = possible;
            next_possible.constrain(guess_i, pattern);
            const Node* child = search(next_possible, guess_number + 1);
            out.data[pattern] = child;
            out.ev += child->ev * ((double)count / possible.count);
            if (out.ev >= best_ev) {
                if (log1 && guess_number == LOG_DEPTH - 1) {
                    printf("cannot be optimal, returning early\n");
                    fflush(stdout);
                }
                end_func();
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

    Node search(Possible& possible, WordIndex guess_i, int guess_number) {
        return search(possible, guess_i, guess_number, INFINITY);
    }

    const Node* search(Possible& possible, int guess_number) {
        if (guess_number >= MAX_GUESSES) {
            return &LOSE_NODE;
        }
        start_func();
        auto& trans_table = trans_tables[guess_number];
        auto cached = trans_table.find(possible);
        if (cached != trans_table.end()) {
            end_func();
            return &cached->second;
        }
        Node out;
        if (possible.count == 1) {
            // shortcut for guaranteed win
            out.guess = solutions[*possible.begin()];
            out.ev = PER_GUESS_EVS[guess_number];
            out.data[ALL_GREENS_PATTERN] = nullptr;
        } else if (possible.count == 2) {
            // shortcut for 50/50 chances
            WordIndex word1 = *possible.begin();
            WordIndex word2 = *std::next(possible.begin());
            // create the first node
            out.guess = solutions[word1];
            out.ev = PER_GUESS_EVS[guess_number] + (PER_GUESS_EVS[guess_number + 1] / 2);
            out.data[ALL_GREENS_PATTERN] = nullptr;
            // create the second node
            Possible possible2 = possible;
            possible2.remove(word1);
            Node* real_out2;
            auto& trans_table_2 = trans_tables[guess_number + 1];
            auto cached2 = trans_table_2.find(possible2);
            if (cached2 != trans_table_2.end()) {
                real_out2 = &cached2->second;
            } else {
                Node out2;
                out2.guess = solutions[word2];
                out2.ev = PER_GUESS_EVS[guess_number + 1];
                out2.data[ALL_GREENS_PATTERN] = nullptr;
                // save it in the transposition table
                real_out2 = &(trans_table_2.emplace(possible2, std::move(out2)).first->second);
            }
            out.data[get_pattern_solution_solution(word1, word2)] = real_out2;
        } else {
            out.ev = INFINITY;
            for (WordIndex i = 0; i < guesses.size(); i++) {
                if (log2) {
                    indent2();
                    printf("Running guess '%s'\n", guesses[i]);
                    fflush(stdout);
                }
                Node value = search(possible, i, guess_number, out.ev);
                if (value.ev < out.ev) {
                    if (log2) {
                        indent2();
                        printf("New best guess found (ev = %.3f)!\n", value.ev);
                        fflush(stdout);
                    }
                    out = std::move(value);
                }
            }
            if (out.ev == INFINITY) {
                out.guess = "(unsolvable)";
            }
        }
        // store the node in the transposition table
        Node* real_out = &(trans_table.emplace(possible, std::move(out)).first->second);
        end_func();
        return real_out;
    }

};


int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    load_word_lists();
    precompute_patterns();
    Searcher searcher;
    Possible possible = Possible();
    printf("Searching\n");
    // full tree of word
        // WordIndex guess_i = guesses.index_of("crane");
        // const Node tree = searcher.search(possible, guess_i, 0);
    // best continuations
        possible.constrain_slow("salet", Pattern(189));
        printf("%zu possible solutions\n", (size_t)possible.count);
        const Node& tree = *searcher.search(possible, 1);
    printf("\nTree:\n");
    tree.print();
}
