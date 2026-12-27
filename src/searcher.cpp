
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <unordered_map>

#include "params.cpp"
#include "base.cpp"


struct Node {
    double expected_value = INFINITY;
    // values can be null pointers
    std::unordered_map<Pattern, Node*> data;
};


class Searcher {

public:

    std::unordered_map<Possible, Node> table;
    Possible possible_stack[MAX_GUESSES + 1];
    int start_guess_number = 1;

    Searcher() {
        reset();
    }

    void reset() {
        possible_stack[0] = Possible();
        start_guess_number = 1;
    }

    void make_guess(Word guess, Word answer) {
        start_guess_number++;
        Possible& possible = possible_stack[start_guess_number];
        possible = possible_stack[start_guess_number - 1];
        possible.constrain(guess, answer);
    }

    // guess count based
    Node search(int guess) {
        Possible& possible = possible_stack[guess];
        for (size_t i = 0; i < ; i++) {

        }
    }

    Node search() {
        return search(start_guess_number);
    }

};


int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    load_word_lists();
}
