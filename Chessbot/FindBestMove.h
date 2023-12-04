#pragma once
#include "Position.h"


// if searched, that means moves for it have been generated already
// if searched = 2, that means its just mate or stalemate. no more calculations ever required
typedef struct {
	U64 hash;
	int searched;
	int eval;
	U16 depth;
	U16 move;
} MoveEntry;


void InitTranspositionTable();
void SetHashEntry(U64 hash, MoveEntry mv);
MoveEntry GetHashEntry(U64 hash);
int SeenBefore(U64 hash);


MoveEntry NegaMax(Position* position, U16 depth, int maximizing_player, int alpha, int beta, int extensions_left, U16 best_move);
MoveEntry IterativeDeepSearch(Position* position, U16 target_depth, int maximizing_player);

const extern int max_depth;