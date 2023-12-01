#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>

const int max_depth = 6;



#define TT_TABLE_SIZE 10000000

// hash table
static struct {
	// ten million positions - 160 mb
	MoveEntry positions[TT_TABLE_SIZE];
} tt;


void InitTranspositionTable() {
	memset(tt.positions, 0ULL, sizeof(MoveEntry) * TT_TABLE_SIZE);
}


static inline void SetHashEntry(U64 hash, MoveEntry mv) {
	tt.positions[hash % TT_TABLE_SIZE] = mv;
}



static inline MoveEntry GetHashEntry(Position *pos) {
	return tt.positions[pos->hash % TT_TABLE_SIZE];
}

int SeenBefore(Position* pos) {
	return (GetHashEntry(pos).hash == 0ULL) ? 0 : 1;
}




MoveEntry IterativeDeepSearch(Position* position, U16 target_depth, int maximizing_player) {
	int alpha = -INF;
	int beta = INF;

	U16 depth;
	MoveEntry best;
	for (depth = 1; depth < target_depth; depth++) {
		// sort best moves
		best = NegaMax(position, depth, maximizing_player, alpha, beta, 2);
	}
	return best;
}




MoveEntry NegaMax(Position* position, U16 depth, int maximizing_player, int alpha, int beta, int extensions_left) {
	MoveEntry res = { position->hash, 0, depth, position->last_move };

	// if we've seen the position before at a higher depth, its a threefold or we've already done a better search of it
	if (SeenBefore(position)) {
		// Seen position before
		if (depth != 0 && GetHashEntry(position).depth >= depth) {
			return GetHashEntry(position);
		}
	}

	Moves candidates = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	{
		// sort moves based on how likely they are to be best
		int recaptures = 0;
		int normal_captures = 0;
		int checks = 0;

		for (int i = 0; i < candidates.count; i++) {
			U16 move = candidates.moves[i];
			if (!IsMoveLegal(position, move)) {
				RemoveMove(&candidates, i);
				i--;
				continue;
			}

			if (position->last_move != 0 && to_sqr(move) == to_sqr(position->last_move)) {
				if (i != 0) {
					SwapMove(&candidates, recaptures, i);
				}
				recaptures++;
			}
			else if (position->colorBB[!position->turn] & square_bb(to_sqr(move))) {
				SwapMove(&candidates, recaptures + normal_captures, i);
				normal_captures++;
			}
			else {
				// note: this doesn't ACTUALLY check for if it gives check or not. it literally only checks for direct attacks
				PieceType pt = PositionGetPiece(position, from_sqr(move));
				if (pt == PAWN || pt == KING) {
					continue;
				}
				int gives_check = does_piece_attack_square(position, pt, to_sqr(move), position->king_squares[!position->turn]);
				if (gives_check) {
					SwapMove(&candidates, recaptures + normal_captures + checks, i);
					checks++;
				}
			}
		}
	}

	if (candidates.count==0) {
		if (position->is_check) {
			res.eval = -INF + 100 - depth;
		}
		else {
			res.eval = 0;
		}
		SetHashEntry(position->hash, res);
		return res;
	} if (depth == 0) {
		res.eval = FlatEvaluate(position);
		SetHashEntry(position->hash, res);
		return res;
	}
	res.move = candidates.moves[0];


	int max_eval = -INF;
	for (int ind = 0; ind < candidates.count; ind++) {
		U16 move = candidates.moves[ind];
		Position copy = *position;
		PositionMakeMove(&copy, move);
		
		// hash the node before negamax so when called recursively
		// we know we've seen the position before
		MoveEntry node = { copy.hash, 0, 0, move };

		// just disable extensions for now until we have depth incrementing instead of decrementing

		// check extensions (both giving and receiving) extend as long as possible
		//if (depth == 1 && extensions_left > 0 && (copy.is_check || position->is_check)) {
		//	node = NegaMax(&copy, depth, !maximizing_player, -beta, -alpha, extensions_left-1);
		//} else if (depth == 1 && extensions_left > 0 && position->board[to_sqr(move)]) {
		//	// check extensions
		//	node = NegaMax(&copy, depth, !maximizing_player, -beta, -alpha, extensions_left-1);
		//} else {
		//}
			
		SetHashEntry(copy.hash, node);
		node = NegaMax(&copy, depth - 1, !maximizing_player, -beta, -alpha, extensions_left);
		node.eval *= -1;
		//printf("New best move: %d to %d\tEval: %d\n", from_sqr(move), to_sqr(move), res.eval);
		if (node.eval > max_eval) {
			max_eval = node.eval;
			res.eval = max_eval;
			res.move = move;
		}
		
		alpha = MAX(alpha, node.eval);
		if (alpha >= beta) {
			break;
		}
	}
	SetHashEntry(position->hash, res);
	return res;
}