#pragma once
#include "Move.h"
#include "Piece.h"
#include "Position.h"

struct SearchNode {
	uint16_t move;
	int eval;
};
typedef struct SearchNode SearchNode;


SearchNode minimax(Position *pos, int depth, int alpha, int beta);