#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>


SearchNode MiniMax(Position* position, int depth, int maximizing_player, int alpha, int beta) {
	SearchNode res = { 0,0 };
	
	CArray *candidates = PositionGenerateMoves(position, maximizing_player);
	Position copy;
	PositionRemoveIllegalMoves(position, candidates);
	
	if (candidates->size == 0) {
		CArray_terminate(candidates);
		memcpy(&copy, position, sizeof(Position));
		CArray *responses = PositionGenerateMoves(&copy, copy.white_turn ? 0 : 1);
		
		U16 king_sqr;
		if (maximizing_player) {
			king_sqr = lsb(position->whiteKing);
		} else {
			king_sqr = lsb(position->blackKing);
		}

		int checkmate = 0;
		for (int response_ind = 0; response_ind < responses->size; response_ind++) {
			U16 response = *(U16*)CArray_get(responses, response_ind);
			// check if the destination square is the square of the king
			if (to_sqr(response) == king_sqr) {
				checkmate = 1;
				break;
			}
		} if (checkmate) {
			if (maximizing_player) {
				res.eval = -INF + 100 - depth;
			} else {
				res.eval = INF - 100 + depth;
			}
		} else {
			res.eval = 0;
		}
		CArray_terminate(responses);
		res.move = CreateMove(h1, h1);
		return res;
	} if (depth == 0) {
		res.eval = FlatEvaluate(position);
		CArray_terminate(candidates);
		return res;
	}
	res.move = *(U16*)CArray_back(candidates);

	if (maximizing_player) {
		int max_eval = -INF;
		for (int ind = 0; ind < candidates->size; ind++) {
			U16 move = *(U16*)CArray_get(candidates, ind);
			U16 special = get_special_type(move);
			memcpy(&copy, position, sizeof(Position));
			PositionMakeMove(&copy, move);
			SearchNode node = MiniMax(&copy, depth - 1, 0, alpha, beta);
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
		CArray_terminate(candidates);
		return res;
	} else {
		int min_eval = INF;
		for (int ind = 0; ind < candidates->size; ind++) {
			U16 move = *(U16*)CArray_get(candidates, ind);
			U16 special = get_special_type(move);

			memcpy(&copy, position, sizeof(Position));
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
		CArray_terminate(candidates);
		return res;
	}
}