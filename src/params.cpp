
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <math.h>


// game controls

// word length
#define MACRO_WORD_LENGTH 5
constexpr int WORD_LENGTH = MACRO_WORD_LENGTH;
using PatternUint = uint8_t;
constexpr PatternUint PATTERN_COUNT = 243;

// max guesses
constexpr int MAX_GUESSES = 6;

// word list lengths
using WordIndex = uint16_t;
constexpr WordIndex GUESS_COUNT = 12972;
constexpr WordIndex SOLUTION_COUNT = 2313;


// search controls

// theshold at which entropy search is used to prune
constexpr WordIndex ENTROPY_SEARCH_SORT_THRESHOLD = 7;

// maximum EV, should be very large but not infinite
constexpr double MAX_EV = 1.0e+9;

// GEV
#define EV_FORMAT "%.4g"
constexpr double TOTAL_GUESS_EVS[MAX_GUESSES + 1] = {
    1.0,
    2.0,
    3.0,
    4.0,
    5.0,
    6.0,
    MAX_EV,
};

// ?EV
// #define EV_FORMAT "%.5g"
// constexpr double ENTRY_TIME = 2.0;
// constexpr double RECALL_TIME = 2.0;
// constexpr double TOTAL_GUESS_EVS[MAX_GUESSES + 1] = {
//     (ENTRY_TIME * 1 + RECALL_TIME * 0) - 15.0,
//     (ENTRY_TIME * 2 + RECALL_TIME * 1) - 15.0,
//     (ENTRY_TIME * 3 + RECALL_TIME * 2) - 15.0,
//     (ENTRY_TIME * 4 + RECALL_TIME * 3) - 5.0,
//     (ENTRY_TIME * 5 + RECALL_TIME * 4) + 5.0,
//     (ENTRY_TIME * 6 + RECALL_TIME * 5) + 15.0,
//     (ENTRY_TIME * 6 + RECALL_TIME * 5) + 60.0,
// };


// computed

constexpr double PER_GUESS_EVS[MAX_GUESSES + 4] = {
    TOTAL_GUESS_EVS[0],
    TOTAL_GUESS_EVS[1] - TOTAL_GUESS_EVS[0],
    TOTAL_GUESS_EVS[2] - TOTAL_GUESS_EVS[1],
    TOTAL_GUESS_EVS[3] - TOTAL_GUESS_EVS[2],
    TOTAL_GUESS_EVS[4] - TOTAL_GUESS_EVS[3],
    TOTAL_GUESS_EVS[5] - TOTAL_GUESS_EVS[4],
    TOTAL_GUESS_EVS[6] - TOTAL_GUESS_EVS[5],
    TOTAL_GUESS_EVS[6],
    TOTAL_GUESS_EVS[6],
    TOTAL_GUESS_EVS[6],
};

constexpr double PER_GUESS_5050_EVS[MAX_GUESSES + 4] = {
    PER_GUESS_EVS[0] + (PER_GUESS_EVS[1] / 2),
    PER_GUESS_EVS[1] + (PER_GUESS_EVS[2] / 2),
    PER_GUESS_EVS[2] + (PER_GUESS_EVS[3] / 2),
    PER_GUESS_EVS[3] + (PER_GUESS_EVS[4] / 2),
    PER_GUESS_EVS[4] + (PER_GUESS_EVS[5] / 2),
    PER_GUESS_EVS[5] + (PER_GUESS_EVS[6] / 2),
    PER_GUESS_EVS[6],
    PER_GUESS_EVS[6],
    PER_GUESS_EVS[6],
};

constexpr int POWERS_OF_3[WORD_LENGTH] = {
    1,
    3,
    9,
    27,
    81,
};
