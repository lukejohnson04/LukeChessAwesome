#pragma once
#include "Position.h"

typedef struct {
	U16 move;
	int eval;
} SearchNode;

SearchNode NegaMax(Position* position, int depth, int maximizing_player, int alpha, int beta, int extensions_left);

const extern int max_depth;