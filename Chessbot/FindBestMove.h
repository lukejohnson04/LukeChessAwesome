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

void SearchSystemInit();
SearchNode IterativeDeepSearch(Position* position, U8 target_depth);