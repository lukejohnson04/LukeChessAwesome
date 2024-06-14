#pragma once

#include "Position.h"
#include "assert.h"
#define MAX(a,b) (((a)>(b))?(a):(b))
#define MIN(a,b) (((a)<(b))?(a):(b))


#define OPENING 0
#define MIDDLEGAME 1
#define ENDGAME 2

extern int evaluated_positions;
extern int pawn_transpositions;

static const int piece_values[PIECE_COUNT] = {
	0,
	100,
	300,
	300,
	500,
	900,
	4000 // don't make this inf, this is just used for MVV LVA
};

inline int get_piece_value(PieceType pt) {
	return piece_values[pt];
}

void EvalSystemInit();
extern inline int FlatEvaluate(Position *pos);
inline int GetGamestate(Position *pos) {
	pos->piece_count_total = pos->piece_count[WHITE*7] + pos->piece_count[BLACK*7] - (2 + pos->piece_count[PAWN + WHITE*7] + pos->piece_count[PAWN + BLACK*7]);
	// determine phase of the game
	int res = OPENING;
	if (pos->piece_count_total <= 7) {
		res = ENDGAME;
	} else if (pos->piece_count_total <= 11) {
		res = MIDDLEGAME;
	}
	return res;
}

inline int IsDeadDraw(Position *pos) {
    if (pos->pieceBB[PAWN]==0ULL) {
        // don't need to subtract pawns from total piece count since we know there aren't any!
        int piece_count_total = pos->piece_count[WHITE*7] + pos->piece_count[BLACK*7] - 2;
		// insufficient material
		if (piece_count_total == 0) {
			return 1;
		} else if (piece_count_total == 1 && (pos->pieceBB[KNIGHT] || pos->pieceBB[BISHOP])) {
			return 1;
		} else if (piece_count_total == 2 && pos->piece_count[WHITE*7] == pos->piece_count[BLACK*7] && (!pos->pieceBB[QUEEN] && !pos->pieceBB[KING])) {
			return 1;
        }
	}
    return 0;
}