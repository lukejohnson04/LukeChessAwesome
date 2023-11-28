#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>


//typedef struct {
//	U16 moves[218];
//	int count;
//} Moves;
//
//void AddMove(Moves* moves, U16 move) {
//	moves->moves[moves->count] = move;
//	moves->count++;
//}
//

SearchNode MiniMax(Position* position, int depth, int maximizing_player, int alpha, int beta) {
	SearchNode res = { 0,0 };
	
	CArray *candidates = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	Position copy;
	PositionRemoveIllegalMoves(position, candidates);
	
	if (candidates->size == 0) {
		CArray_terminate(candidates);
		
		U16 king_sqr;
		if (maximizing_player) {
			king_sqr = lsb(position->whiteKing);
		} else {
			king_sqr = lsb(position->blackKing);
		}

		if (PositionIsCheck(position, position->turn)) {
			if (maximizing_player) {
				res.eval = -INF + 100 - depth;
			} else {
				res.eval = INF - 100 + depth;
			}
		} else {
			res.eval = 0;
		}
		res.move = CreateMove(h1, h1);
		return res;
	} if (depth == 0) {
		res.eval = FlatEvaluate(position);
		CArray_terminate(candidates);
		return res;
	}
	res.move = *(U16*)CArray_back(candidates);

	// sort moves based on how likely they are to be best
	if (position->last_move !=0) {
		int recaptures = 0;
		int normal_captures = 0;
		int checks = 0;
		for (int i = 0; i < candidates->size; i++) {
			U16 move = *(U16*)CArray_get(candidates, i);

			if (to_sqr(move) == to_sqr(position->last_move)) {
				if (i != 0) {
					CArray_swap(candidates, recaptures, i);
				}
				recaptures++;
			} else if (position->colorBB[!position->turn] & square_bb(to_sqr(move))) {
				CArray_swap(candidates, recaptures + normal_captures, i);
				normal_captures++;
			} else {
				int gives_check = does_piece_attack_bb(position, PositionGetPiece(position, from_sqr(move)), to_sqr(move), position->pieceBB[KING] & position->colorBB[!position->turn]);
				if (gives_check) {
					CArray_swap(candidates, recaptures + normal_captures+checks, i);
					checks++;
				}
			}
		}
	}


	if (maximizing_player) {
		int max_eval = -INF;
		for (int ind = 0; ind < candidates->size; ind++) {
			U16 move = *(U16*)CArray_get(candidates, ind);
			U16 special = get_special_type(move);
			memcpy(&copy, position, sizeof(Position));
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