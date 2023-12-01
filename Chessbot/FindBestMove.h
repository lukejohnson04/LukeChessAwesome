#pragma once
#include "Position.h"



typedef struct {
	U64 hash;
	int eval;
	U16 depth;
	U16 move;
} MoveEntry;


void InitTranspositionTable();
MoveEntry NegaMax(Position* position, U16 depth, int maximizing_player, int alpha, int beta, int extensions_left);
MoveEntry IterativeDeepSearch(Position* position, U16 target_depth, int maximizing_player);

const extern int max_depth;