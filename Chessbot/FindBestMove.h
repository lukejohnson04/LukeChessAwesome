#pragma once
#include "Position.h"


// if searched, that means moves for it have been generated already
// if searched = 2, that means its just mate or stalemate. no more calculations ever required


typedef struct {
    int eval;
    U16 move;
    U8 depth;
} SearchNode;

static inline SearchNode CreateSearchNode(U16 move, int eval, U8 depth) {
    SearchNode res;
    res.move = move;
    res.eval = eval;
    res.depth = depth;
    return res;
}

void PrintMoveStack();
void SearchSystemInit();
void IterativeDeepSearch(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime, int n_search_depth);
//int StaticExchangeEvaluation(U16 move, const Color og_color);
void SearchDebug();
Position *GetSearchPosition();
void DebugOutputMoveScores();
