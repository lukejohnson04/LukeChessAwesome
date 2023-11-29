#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>



SearchNode MiniMax(Position* position, int depth, int maximizing_player, int alpha, int beta) {
	SearchNode res = { 0,0 };
	
	Moves candidates = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	
	{
		// sort moves based on how likely they are to be best
		int recaptures = 0;
		int normal_captures = 0;
		int checks = 0;

		for (int i = 0; i < candidates.count; i++) {
			U16 move = candidates.moves[i];
			//if (!IsMoveLegal(position, move)) {
			//	RemoveMove(&candidates, i);
			//	i--;
			//	continue;
			//}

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
			if (maximizing_player) {
				res.eval = -INF + 100 - depth;
			}
			else {
				res.eval = INF - 100 + depth;
			}
		}
		else {
			res.eval = 0;
		}
		return res;
	} if (depth == 0) {
		res.eval = FlatEvaluate(position);
		return res;
	}
	res.move = candidates.moves[0];


	if (maximizing_player) {
		int max_eval = -INF;
		for (int ind = 0; ind < candidates.count; ind++) {
			U16 move = candidates.moves[ind];
			Position copy = *position;
			PositionMakeMove(&copy, move);
			SearchNode node = MiniMax(&copy, depth - 1, 0, alpha, beta);
			//printf("New best move: %d to %d\tEval: %d\n", from_sqr(move), to_sqr(move), res.eval);
			if (node.eval > max_eval) {
				max_eval = node.eval;
				res.eval = max_eval;
				res.move = move;
			}
			alpha = MAX(alpha, node.eval);
			if (beta <= alpha) {
				break;
			}
		}
		return res;
	} else {
		int min_eval = INF;
		for (int ind = 0; ind < candidates.count; ind++) {
			U16 move = candidates.moves[ind];
			Position copy = *position;
			PositionMakeMove(&copy, move);
			SearchNode node = MiniMax(&copy, depth - 1, 1, alpha, beta);
			if (node.eval < min_eval) {
				min_eval = node.eval;
				res.eval = min_eval;
				res.move = move;
			}
			if (node.eval < beta) {
				beta = node.eval;
			}
			if (beta <= alpha) {
				break;
			}
		}
		return res;
	}
}