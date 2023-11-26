#include "Search.h"
#include "Evaluate.h"
#include "Position.h"

#include "c_array.h"
#include <stdio.h>



SearchNode minimax(Position* pos, int depth, int alpha, int beta) {
	SearchNode res = { 0, 0 };
	const char color = pos->current_turn;
	if (depth == 0) {
		res.eval = FlatEvaluate(pos);
		return res;
	}

	CArray candidates;
	CArray_init(&candidates, sizeof(SearchNode));

	int candidate_count = 6;

	GenerateAttackBitboard(pos, &pos->bb_control, &candidates, pos->current_turn);

	res.eval = -INF;
	if (color == PIECE_BLACK) {
		res.eval = INF;
	}

	if (candidates.size == 0) {
		CArray_terminate(&candidates);
		// checkmate
		if (!PositionIsCheck(pos, color)) {
			// stalemate
			//PositionOutputDebug(*pos);
			res.eval = 0;
		}
		return res;
	}


	{
		for (int i = 0; i < candidates.size; i++) {
			SearchNode* nd = (SearchNode*)CArray_get(&candidates, i);
			PositionMakeMove(pos, nd->move);
			nd->eval = FlatEvaluate(pos);
			//if (is_check(nd->move)) {
			//	int bonus = 200;
			//	if (color == PIECE_BLACK) {
			//		bonus = -bonus;
			//	}
			//	nd->eval += bonus;
				//printf("move %d to %d has eval of %d\n", from_sqr(nd->move), to_sqr(nd->move), nd->eval);
			//}
			PositionUnmakeMove(pos, nd->move);
		}

	}
	if (candidates.size <= candidate_count) {
		candidate_count = candidates.size;
	}
	else {
		if (color == PIECE_WHITE) {
			for (int i = 0; i < candidate_count; i++) {
				SearchNode back = *(SearchNode*)(CArray_get(&candidates, candidates.size - i - 1));
				for (int n = 0; n < candidates.size - i - 1; n++) {
					SearchNode curr = *(SearchNode*)(CArray_get(&candidates, n));
					if (curr.eval > back.eval) {
						CArray_swap(&candidates, n, candidates.size - i - 1);
						back = curr;
					}
				}
			}
		}
		else {
			for (int i = 0; i < candidate_count; i++) {
				SearchNode back = *(SearchNode*)(CArray_get(&candidates, candidates.size - i - 1));
				for (int n = 0; n < candidates.size - i - 1; n++) {
					SearchNode curr = *(SearchNode*)(CArray_get(&candidates, n));
					if (curr.eval < back.eval) {
						CArray_swap(&candidates, n, candidates.size - i - 1);
						back = curr;
					}
				}
			}
		}
	}


	// just do minimax / full in depth search on the top five moves with the best eval
	for (int i = 0; i < candidate_count; i++) {
		SearchNode candidate = (*(SearchNode*)CArray_get(&candidates, candidates.size - i - 1));
		uint16_t mv = candidate.move;

		PositionMakeMove(pos, mv);
		SearchNode evalNode = minimax(pos, depth - 1, alpha, beta);
		PositionUnmakeMove(pos, mv);

		if (color == PIECE_WHITE) {
			if (evalNode.eval > res.eval) {
				res.eval = evalNode.eval;
				res.move = mv;
			}
			if (res.eval > alpha) {
				alpha = res.eval;
			}
			if (beta <= alpha) {
				break;
			}
		}
		else if (color == PIECE_BLACK) {
			if (evalNode.eval < res.eval) {//(depth == 8 && evalNode.eval > res.eval) || (depth != 8 && evalNode.eval < res.eval)) {
				res.eval = evalNode.eval;
				res.move = mv;
				if (depth == 8) {
					printf("New best %d: %d to %d: eval %d\n", i + 1, from_sqr(mv), to_sqr(mv), res.eval);
				}
			}
			if (res.eval < beta) {
				beta = res.eval;
			}
			if (beta <= alpha) {
				break;
			}
		}
		else {
			printf("FUCKFUCKFUCK\n");
		}
	}
	if (res.eval == -INF) {
		printf("candidates: %d as color: %d\n", candidate_count, color);
	}

	//CArray_terminate(&moves);
	CArray_terminate(&candidates);
	if (depth == 8) {
		printf("Returning: %d\n", res.eval);
	}
	return res;
}