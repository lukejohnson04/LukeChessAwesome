#pragma once
#include "Position.h"
#include <time.h>

#define NUM_THREADS 1

// if searched, that means moves for it have been generated already
// if searched = 2, that means its just mate or stalemate. no more calculations ever required


typedef struct {
    U32 white_time_ms;
    U32 black_time_ms;
    U32 white_increment_ms;
    U32 black_increment_ms;
    int fixed_movetime;
    int search_depth;

    double time_max;
} GlobalSearchState;

extern GlobalSearchState search_state;
extern int stopped;
extern clock_t start;

void stop_search_threads();

void PrintMoveStack();
void SearchSystemInit();
void IterativeDeepSearch(int main_thread);
void start_search_threads(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime, int search_depth);
void SearchDebug();
Position *GetSearchPosition();
void DebugOutputMoveScores();
void DebugQueiscence();
