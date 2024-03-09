#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"
#include "Transposition.h"
#include "Bitboard.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#define FINISHED_EVALUATING_DEPTH 254
#define NULL_PRUNE_DEPTH 3

#define LMR_REDUCTION_LIMIT 3
#define LMR_FULL_DEPTH_MOVES 2

const int MAX_CHECK_EXTENSIONS = 4;

int total_searched = 0;
static int transpositions=0;

static int stopped=0;
static int timer_enabled=0;
static clock_t start;
#ifdef debug
static double time_max = 7.0;
#else
static double time_max = 4.0;
#endif
static int search_depth=0;


static inline int me_compare_maximize(const void* a, const void* b) {
	int l = ((SearchNode*)a)->eval;
	int r = ((SearchNode*)b)->eval;
	return (r - l);
}

static inline int me_compare_minimize(const void* a, const void* b) {
	const SearchNode* va = (SearchNode*)a;
	const SearchNode* vb = (SearchNode*)b;
	return va->eval - vb->eval;
}


typedef struct {
	U16 move;
	int score;
} move_order_node;


global_variable Position search_pos;
inline Position *GetSearchPosition() {
	return &search_pos;
}

static inline int score_move(U16 move, U16 prev_best);
static inline void quicksort(move_order_node* scores, Moves *moves, int first, int last);
static inline int Search(int alpha, int beta, int depth);
static void OrderMoves(Moves* moves, U16 prev_best);
static int ply;

static int MVV_LVA[7][7];

static U16 killer_moves[256][3];
// history moves are moves that could potentially be good in many positions
// for example there could be many positions where Ng5 is a great move, so
// when we first calculate it as good and it surpasses alpha, we store it in
// here.
static int history_moves[2][7][64];

// length of each line
static int pv_length[256];
static U16 pv_table[256][256];


void PrintMoveStack(Position *e_pos) {
	PositionState *it = e_pos->st;
	int plycp=ply;
	while (plycp--) {
		it--;
	}
	for (plycp=0; plycp < ply; plycp++) {
		output_move_str(it->last_move);
		printf(" ");
		it++;
	}
	printf("\n");
}


void SearchSystemInit() {
	for (PieceType victim=PAWN; victim<=QUEEN; victim++) {
		for (PieceType aggressor=PAWN; aggressor<=KING; aggressor++) {
			int diff = get_piece_value(victim) - get_piece_value(aggressor);
			MVV_LVA[victim][aggressor] = diff;
		}
	}
	memset(pv_table, 0, 256 * 256 * sizeof(U16));
	memset(pv_length, 0, 256 * sizeof(int));
	memset(history_moves, 0, 2*7*64 * sizeof(int));
	memset(killer_moves, 0, 256*3 * sizeof(U16));
	// Position pos;
	// PositionLoadFen(&pos, startpos_fen);
	// PositionMakeMove(&pos, CreateMove(e2, e4));
	// PositionMakeMove(&pos, CreateMove(b8, c6));
	// PositionMakeMove(&pos, CreateMove(d1, h5));
	// PositionMakeMove(&pos, CreateMove(g8, f6));
	// PositionMakeMove(&pos, CreateMove(b2, b4));
	// Moves moves = PositionGenerateMoves(&pos, pos.turn);
	// OrderMoves(&moves, &pos);
	// DebugOutputPosition(&pos);
}



static int gs;

inline void IterativeDeepSearch(U32 white_time_ms, U32 black_time_ms) {
	// reset data structures
	memset(killer_moves, 0, 256*3 * sizeof(U16));
	memset(history_moves, 0, 2*7*64 * sizeof(int));

	int eval=INF;
	int depth;
	stopped = 0;
	// it takes like 2 seconds to do depth 6, but only like 10 seconds to do depth 8... WTF?!?!
	//return NegaMax(position, target_depth, maximizing_player, -INF, INF, 2, 0);
	//Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	total_searched = 0;
	transpositions=0;
	ply=0;
	gs = GetGamestate(&search_pos);
	// search length
	timer_enabled = 1;

	double time_left = (double)(search_pos.turn == WHITE ? white_time_ms : black_time_ms) / 1000.0;
	// allocate less time if you've seen the move before
	// TT_Entry tt = TT_GetEntry(position->hash);
	// if (tt.key == position->hash && tt.depth >= 10) {
	// 	time_max /= 2.0;
	// }
	if (gs == MIDDLEGAME) {
		time_max = time_left / 15.0;
	} else {
		time_max = time_left / 20.0;
	}
	// allocate less time if they're playing the primary variation
	if (search_pos.st->last_move && search_pos.st->last_move == pv_table[0][1]) {
		time_max /= 1.5;
	}
	int target_depth = 24;
	int alpha = -INF;
	int beta = INF;
	start = clock();
	evaluated_positions = 0;
	int missed_windows=0;
	depth=1;

	memset(pv_table, 0, 256 * 256 * sizeof(U16));
	memset(pv_length, 0, 256 * sizeof(int));
	TT_ClearDebugInfo();
	//U16 prev_move;
	for (; depth <= target_depth; depth++) {
		if (stopped) {
			break;
		}
		// sort best moves
		clock_t start_this_iter = clock();
		
		search_depth = depth;
		// alpha = -INF;
		// beta = INF;
		// prev_move = best_move;
	 	eval = Search(alpha, beta, depth);

		if (eval >= INF_FLOOR) {
			printf("Found mate in %d\n", (INF - eval)/2);
			break;
		}

		// if (eval <= alpha || eval >= beta) {
		// 	alpha = -INF;
		// 	beta = INF;
		// 	depth--;
		// 	missed_windows++;
		// 	continue;
		// }
		// if (missed_windows < 2) {
		// 	alpha = eval - 50;
		// 	beta = eval + 50;
		// } else {
		// 	alpha = -INF;
		// 	beta = INF;
		// }

		printf("info cp %d 	depth %d 	move count %d	nodes searched %d	", eval, depth, pv_length[0], total_searched);
		// trace pv
		// TT_Entry *tte = TT_GetEntry(pos.st->hash);
		// int len=0;
		// U64 hashes[128];
		// const U64 start_hash = pos.st->hash;
		// while (tte && TT_IsPvNode(tte)) {
		// 	assert(tte->key == pos.st->hash);
		// 	output_move_str(tte->move);
		// 	PositionMakeMove(&pos, tte->move);
		// 	hashes[len] = pos.st->hash;
		// 	tte = TT_GetEntry(pos.st->hash);
		// 	len++;
		// 	ply++;
		// 	printf(" ");
		// }
		// while (len--) {
		// 	assert(hashes[len] == pos.st->hash);
		// 	PositionUnmakeMove(&pos);
		// 	ply--;
		// }
		// assert(start_hash == pos.st->hash);
		for (int i=0; i<pv_length[0]; i++) {
			if (pv_table[0][i] == MOVE_NONE || pv_table[0][i] == MOVE_NULL) {
				break;
			}
			output_move_str(pv_table[0][i]);
			printf(" ");
		}
		printf("\n");
		if (timer_enabled) {
			clock_t end = clock();
			double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
			double time_this_iter = ((double) (end - start_this_iter)) / CLOCKS_PER_SEC;
			if ((time_max - time_used_total) <= time_this_iter*2.0) {
				stopped = 1;
				break;
			}
		}
	}
	clock_t end = clock();
	double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
	printf("Searched %d nodes in %f seconds\n", total_searched, time_used_total);
	printf("Evaluated %d positions\n", evaluated_positions);
	//printf("Reached depth %d\n", depth);
	TT_DebugOutput();
	printf("Best move has eval: %d\n", search_pos.turn == WHITE ? eval : -eval);
	printf("Missed windows: %d\n", missed_windows);
	TT_Entry *tte = TT_GetEntry(search_pos.st->hash);
	// if (!tte || tte->move == MOVE_NONE) {
	printf("Transpositions: %d\n", transpositions);
	// } else {
	//BestMoveOutput(tte->move);
	assert(tte->move == pv_table[0][0]);
	BestMoveOutput(pv_table[0][0]);
	//}
	if (!tte) {
		printf("Something not good has happened!\n");
	}
	// if (tte->move != pv_table[0][0]) {
	// 	printf("Mismatch! TT move: ");
	// 	output_move_str(tte->move);
	// 	printf("	pv move: ");
	// 	output_move_str(pv_table[0][0]);
	// 	printf("\n");
	// }
}


static inline int score_move(U16 move, U16 prev_best) {
	// if its primary variation put it first
	assert(move != MOVE_NONE);
	if (move == pv_table[0][ply]) {
		return INF;
	} if (move == prev_best) {
		return 100000;
	}
	// promotions
	if (get_special_type(move) == PROMOTION) {
		int score = 75000;
		int promo_type = get_promotion_type(move);
		PieceType new_pt=ANY;
		if (promo_type == PROMOTE_QUEEN) {
			new_pt = QUEEN;
		} else if (promo_type == PROMOTE_KNIGHT) {
			new_pt = KNIGHT;
		} else if (promo_type == PROMOTE_BISHOP) {
			new_pt = BISHOP;
		} else if (promo_type == PROMOTE_ROOK) {
			new_pt = ROOK;
		}
		assert(new_pt != ANY);
		score += get_piece_value(new_pt);
		score += get_piece_value(PositionGetPiece(&search_pos, to_sqr(move)));
		return score;
	}

	// capture
	// doesnt include en passant
	if (get_bit(search_pos.pieceBB[ANY],to_sqr(move))) {
		int capture_score = MVV_LVA[PositionGetPiece(&search_pos, to_sqr(move))][PositionGetPiece(&search_pos, from_sqr(move))];
		return capture_score + 50000;
	}
	// killer moves
	if (move == killer_moves[ply][0]) {
		return 30000;
	} else if (move == killer_moves[ply][1]) {
		return 30000;
	} else if (move == killer_moves[ply][2]) {
		return 30000;
	}
	return history_moves[search_pos.turn][PositionGetPiece(&search_pos, from_sqr(move))][to_sqr(move)];
}



static inline int move_compare_maximize(const void* a, const void* b) {
	const move_order_node *A = (move_order_node*)a, *B = (move_order_node*)b;
	return (A->score < B->score) - (A->score > B->score);
}

static inline void quicksort(move_order_node* scores, Moves* moves, int first, int last) {
	int i, j, pivot;
	if(first<last){
		pivot=first;
		i=first;
		j=last;
		
		while(i<j){
			while(scores[i].score>=scores[pivot].score&&i<last)
				i++;
			while(scores[j].score<scores[pivot].score)
				j--;
			if(i<j){
				move_order_node temp=scores[i];
				scores[i]=scores[j];
				scores[j]=temp;
				moves->moves[i] = scores[i].move;
				moves->moves[j] = scores[j].move;
			}
		}

		move_order_node temp=scores[pivot];
		scores[pivot]=scores[j];
		scores[j]=temp;
		moves->moves[pivot] = scores[j].move;
		moves->moves[j] = scores[j].move;

		quicksort(scores,moves,first,j-1);
		quicksort(scores,moves,j+1,last);
	}
}



static void OrderMoves(Moves* moves, U16 prev_best) {
	move_order_node move_scores[218];

	for (int ind=0; ind<moves->count; ind++) {
		move_scores[ind].move = moves->moves[ind];
		move_scores[ind].score = score_move(moves->moves[ind], prev_best);
	}

	qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
	for (int ind=0; ind<moves->count; ind++) {
		moves->moves[ind] = move_scores[ind].move;
	}
}

static void OrderCaptures(Moves* moves, U16 prev_best) {
	move_order_node move_scores[218];
	for (int ind=0; ind<moves->count; ind++) {
		const U16 move = moves->moves[ind];
		move_scores[ind].move = move;
		int score;
		if (move == prev_best) {
			score = 20000;
		} else {
			//score = StaticExchangeEvaluation(&pos, move, pos.turn);
			score = MVV_LVA[PositionGetPiece(&search_pos, to_sqr(move))][PositionGetPiece(&search_pos, from_sqr(move))];
		}
		move_scores[ind].score = score;
	}

	qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
	for (int ind=0; ind<moves->count; ind++) {
		moves->moves[ind] = move_scores[ind].move;
	}
}





static inline void check_time() {
	if (timer_enabled == 0) {
		return;
	}
	clock_t end = clock();
	double time_used = ((double) (end - start)) / CLOCKS_PER_SEC;
	if (time_used >= time_max) {
		stopped = 1;
	}
}


// if you find a bound_low / ALL_NODE, and the eval is > alpha, set alpha to that eval
// since it was searched at a greater depth we just narrow the window, without losing
// any accuracy
static inline int read_hash_entry(TT_Entry *previous_results, int *alpha, int *beta) {
	NodeType type = TT_GetNodeType(previous_results);
	if (type == BOUND_HIGH && previous_results->eval >= *beta) {
		return *beta;
	} if (type == BOUND_LOW) {
		if (previous_results->eval <= *alpha) {
			return *alpha;
		} else {
			*(alpha) = previous_results->eval;
		}
	} if (type == BOUND_EXACT) {
		return previous_results->eval;
	}
	return EVAL_NONE;
}


// int StaticExchangeEvaluation(U16 move, Color turn) {
// 	const U16 sqr = to_sqr(move);
// 	U16 attacker_pos = from_sqr(move);
// 	// immediate attackers
// 	U64 xRayUpdate = pos.pieceBB[PAWN] | pos.pieceBB[BISHOP] | pos.pieceBB[ROOK] | pos.pieceBB[QUEEN];
	
// 	U64 occupancy = pos.pieceBB[ANY];
// 	U64 attackers[2];
// 	attackers[WHITE] = attackers_to_col(&pos, sqr, pos.colorBB[BLACK], WHITE);
// 	attackers[BLACK] = attackers_to_col(&pos, sqr, pos.colorBB[WHITE], BLACK);

// 	int scores[32];
// 	int scores_index=0;
// 	scores[0] = get_piece_value(PositionGetPiece(&pos, sqr));
// 	// undefended
// 	PieceType pt = PositionGetPiece(&pos, from_sqr(move));
// 	//attackers[!turn] = attackers_to_col(&pos, sqr, occupancy, !turn);
// 	// This is the piece currently on the square
// 	do {
// 		scores_index++;
// 		scores[scores_index] = get_piece_value(pt) - scores[scores_index-1];
// 		if (MAX(-scores[scores_index-1], scores[scores_index]) < 0) {
// 			break;
// 		}
// 		pop_bit(occupancy, attacker_pos);
// 		pop_bit(attackers[WHITE], attacker_pos);
// 		pop_bit(attackers[BLACK], attacker_pos);
// 		// if (get_bit(xRayUpdate, attacker_pos)) {
// 		// 	// could be discovered attack, need to update
// 		// }
// 		turn = !turn;
// 		//attackers[turn] = attackers_to_col(&pos, sqr, occupancy, turn);
// 		//assert(attackers[turn] != 0);
// 		DebugOutputBB(attackers[turn]);
// 		attacker_pos = GetLeastValuablePiece(attackers[turn], &pt);
// 	} while (attacker_pos != SQUARE_NONE);
// 	printf("%d\r\n", scores_index);
// 	while (--scores_index) {
// 		scores[scores_index-1] = -MAX(-scores[scores_index-1], scores[scores_index]);
// 	}
// 	// heres how it works:
// 	// iterative over every attacker of the piece. take with lowest value piece.
// 	// switch sides. continue.
// 	// when there are no attackers left, we have our final value
// 	// there can't be x ray pieces behind knight or king
// 	return scores[0];
// }


static inline int Quiescence(int alpha, int beta, int depth) {
	int best_eval;
	int stand_pat=-INF;
	U16 best_move = MOVE_NONE;
	if (search_pos.st->is_check) {
		best_eval = -INF;
	} else {
		best_eval = search_pos.st->static_eval;
		// 1. query table for better eval
		TT_Entry *tte = TT_GetEntry(search_pos.st->hash);
		if (tte) {
			// if (tte->eval != EVAL_NONE) {
			// 	best_eval = tte->eval;
			// 	return best_eval;
			if (tte->static_eval != EVAL_NONE) {
				best_eval = tte->static_eval;
			}
			best_move = tte->move;
		}
		if (best_eval == EVAL_NONE) {
			search_pos.st->static_eval = best_eval = FlatEvaluate(&search_pos);
		}

		if (best_eval >= beta) {
			if (!tte) {
				TT_Entry n_entry = CreateTTEntry(search_pos.st->hash, MOVE_NONE, EVAL_NONE, DEPTH_NONE, best_eval, BOUND_HIGH, 0, 0);
				TT_SetEntry(n_entry);
			} else {
				tte->static_eval = search_pos.st->static_eval;
			}
			return best_eval;
		} if (best_eval > alpha) {
			alpha = best_eval;
		} if (best_eval + 950 < alpha) {
			return best_eval;
		}
	}
	if (depth > 8) {
		return best_eval;
	}
	stand_pat = best_eval;

	// TT_Entry *tt = TT_GetEntry(pos.st->hash);
	// int tt_eval = tt ? tt->eval : EVAL_NONE;
	// int tt_eval_read = EVAL_NONE;
	// int tt_static_eval = tt ? tt->static_eval : EVAL_NONE;
	// U16 best_move = tt ? tt->move : MOVE_NONE;
	// U8 tt_depth = tt ? tt->depth : DEPTH_NONE;

	// if (tt_eval != EVAL_NONE && pvNode == 0) {
	// 	tt_eval_read = read_hash_entry(tt, alpha, beta);
	// 	if (tt_eval_read != EVAL_NONE) {
	// 		return tt_eval_read;
	// 	}
	// }

	// if (pos.st->is_check) {
	// 	best_eval = -INF;
	// } else {
	// 	if (tt_static_eval != EVAL_NONE) {
	// 		best_eval = tt_static_eval;
	// 	} else {
	// 		pos.st->static_eval = best_eval = FlatEvaluate(&pos);
	// 		if (tt) {
	// 			tt->static_eval = best_eval;
	// 		}
	// 	}
	// 	if (best_eval >= beta) {
	// 		if (!tt) {
	// 		 	TT_SetEntry(pos.st->hash, EVAL_NONE, DEPTH_NONE, MOVE_NONE, DONT_EXIST, pos.st->static_eval);
	// 		} else if (tt_static_eval == EVAL_NONE) {
	// 		 	tt->static_eval = pos.st->static_eval;
	// 		}
	// 		return best_eval;
	// 	} if (best_eval > alpha) {
	// 		alpha = best_eval;
	// 	}
	// }
	
	// early cutoff	
	// best_eval = tt_static_eval;
	// if (tt_static_eval != EVAL_NONE) {
	// 	pos.st->static_eval = tt_static_eval;
	// }
	// if (pos.st->is_check) {
	// 	best_eval = -INF;
	// } else {
	// 	if (tt) {
	// 		if (tt_eval != EVAL_NONE) {
	// 			best_eval = FlatEvaluate(&pos);
	// 		}
	// 	}
	// 	if (best_eval == EVAL_NONE) {
	// 		pos.st->static_eval = best_eval = FlatEvaluate(&pos);
	// 		tt_static_eval = best_eval;
	// 	}
		
	// 	if (best_eval >= beta) {
	// 		if (!tt) {
	// 			TT_SetEntry(pos.st->hash, best_eval, DEPTH_NONE, MOVE_NONE, BOUND_HIGH, tt_static_eval);
	// 		}
	// 		return best_eval;
	// 	}
	// 	if (best_eval > alpha) {
	// 		alpha = best_eval;
	// 	} else {
	// 		// futility prunning
	// 		if (best_eval + 965 < alpha) {
	// 			return alpha;
	// 		}
	// 	}
	// }
	Moves moves;
	if (search_pos.turn == WHITE) {
		moves = PositionGenerateMoves<MOVE_TYPE_CAPTURE,WHITE>(&search_pos);
	} else {
		moves = PositionGenerateMoves<MOVE_TYPE_CAPTURE,BLACK>(&search_pos);
	}

	if (search_pos.st->is_check) {
		if (moves.count == 0) {
			return eval_mated_in(ply);
		}
		OrderMoves(&moves, best_move);
	} else {
		OrderCaptures(&moves, best_move);
	}
	for (int ind=0; ind<moves.count; ind++) {
		U16 move = moves.moves[ind];
		// if negative static eval, don't bother
		if (search_pos.st->is_check == 0) {
			if (stand_pat + StaticExchangeEvaluation(&search_pos, move, search_pos.turn) < alpha) {
				continue;
			}
		}

		PositionMakeMove(&search_pos, move);
		ply++;
		int eval = -Quiescence(-beta, -alpha, depth+1);
		PositionUnmakeMove(&search_pos);
		ply--;
		if (eval > best_eval) {
			best_eval = eval;
			if (eval > alpha) {
				best_move = move;
				alpha = eval;
				if (eval >= beta) {
					break;
				}
			}
		}
	}
	return best_eval;
}

static inline int Search(int alpha, int beta, int depth) {
	pv_length[ply] = ply;

	check_time();
	if (stopped) {
		return 0;
	}

	
	assert(alpha < beta);

	if (depth <= 0) {
		return Quiescence(alpha, beta, 0);
	}


	int new_depth = DEPTH_NONE;
	U16 best_move = MOVE_NONE;
	int best_eval = -INF;
	int storePV=0;
	
	int zwSearch = (beta-alpha <= 1);

	// retrieve hash table entry
	TT_Entry *tte = TT_GetEntry(search_pos.st->hash);
	int node_type=DONT_EXIST;
	if (tte) {
		// assert(tte->key == pos.st->hash);
		best_move = tte->move;
		node_type = TT_GetNodeType(tte);
		if (zwSearch && tte->depth >= depth && tte->eval != EVAL_NONE) {
			if (node_type == BOUND_HIGH && tte->eval >= beta) {
				transpositions++;
				return beta;
			} else if (node_type == BOUND_LOW) {
				if (tte->eval <= alpha) {
					transpositions++;
					return alpha;
				} else {
					storePV=1;
					best_eval = tte->eval;
					alpha = best_eval;
					if (best_eval >= beta) {
						// add this - if move is capture, then etc.
						if ((search_pos.st+1)->captured == 0) {
							killer_moves[ply][2] = killer_moves[ply][1];
							killer_moves[ply][1] = killer_moves[ply][0];
							killer_moves[ply][0] = best_move;
						}
						transpositions++;
						return beta;
					}
				}
			} else if (node_type == BOUND_EXACT) {
				transpositions++;
				return tte->eval;
			}
		}
	}

	// futility pruning
	if (search_pos.st->is_check == 0 && zwSearch) {
		int futility_eval = best_eval;
		if (best_eval == -INF) {
			if (search_pos.st->static_eval == EVAL_NONE) {
				search_pos.st->static_eval = FlatEvaluate(&search_pos);
			}
			futility_eval = search_pos.st->static_eval;
		}
		if (depth == 1) {
			if (futility_eval + 650 < alpha) {
				return futility_eval;
			}
		}
		if (futility_eval + 650 < alpha) {
			depth--;
		}
	}

	// null pruning
	if (gs != ENDGAME && depth >= NULL_PRUNE_DEPTH && search_pos.st->is_check == 0 && ply) {
		PositionMakeNullMove(&search_pos);
		ply++;
		int R = 2;
		if (depth >= 6) {
			R = depth/3 + 1;
		}
		int null_eval = -Search(-beta, -beta+1, depth-1-R);
		PositionUnmakeNullMove(&search_pos);
		ply--;
		if (stopped) {
			return 0;
		}
		if (null_eval >= beta) {
			return beta;
		}
	}

	// movegen
	Moves moves;
	if (search_pos.turn == WHITE) {
		moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,WHITE>(&search_pos);
	} else {
		moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,BLACK>(&search_pos);
	}
	if (moves.count == 0) {
		if (search_pos.st->is_check) {
			return eval_mated_in(ply);
		} else {
			return 0;
		}
	}
	OrderMoves(&moves, best_move);

	int score;
	total_searched++;

	new_depth = depth-1;

	for (int ind=0; ind<moves.count; ind++) {
		U16 move = moves.moves[ind];
		const PieceType move_piece = PositionGetPiece(&search_pos, from_sqr(move));
		int static_eval=EVAL_NONE;
		if (PositionGetPiece(&search_pos, to_sqr(move))) {
			static_eval = StaticExchangeEvaluation(&search_pos, move, search_pos.turn);
		}
		PositionMakeMove(&search_pos, move);
		ply++;
		const int was_capture = search_pos.st->captured;
		// best move not found yet
		if (ind == 0) {
			score = -Search(-beta,-alpha,new_depth);
		} else {
			if (depth >= LMR_REDUCTION_LIMIT && ind >= LMR_FULL_DEPTH_MOVES && search_pos.st->is_check == 0) {
				int r = 1;
				if (!was_capture) {
					r += (history_moves[!search_pos.turn][move_piece][to_sqr(move)] > 400);
				} else if (static_eval < -100) {
					r++;
				}
				r += zwSearch;
				if (node_type == BOUND_LOW) {
					r++;
				}
				// prune harder if static eval is bad

				score = -Search(-alpha-1,-alpha,new_depth-r);
			} else {
				score = alpha+1;
			}
			if (score > alpha) {
				score = -Search(-alpha-1,-alpha,new_depth);
				if (score > alpha && score < beta) {
					score = -Search(-beta,-alpha,new_depth);
				}
			}
		}
		// do a full search on:
		// 1. the first move in pv node
		// 2. pv nodes that fail high on the zero window
		PositionUnmakeMove(&search_pos);
		ply--;

		if (stopped) {
			return 0;
		}
		
		if (score > best_eval) {
			best_eval = score;
			best_move = move;

			if (best_eval > alpha) {
				storePV=1;
				if (was_capture == 0) {
					history_moves[search_pos.turn][move_piece][to_sqr(move)] += depth*depth;
				}
				alpha = best_eval;

				if (best_eval >= beta) {
					storePV=0;
					if ((search_pos.st+1)->captured == 0) {
						killer_moves[ply][2] = killer_moves[ply][1];
						killer_moves[ply][1] = killer_moves[ply][0];
						killer_moves[ply][0] = move;
					}
					break;
				}
				pv_table[ply][ply] = best_move;
				// copy table upwards
				memcpy(&pv_table[ply][ply+1], &pv_table[ply+1][ply+1], (pv_length[ply+1]-(ply+1)) * sizeof(U16));
				pv_length[ply] = pv_length[ply+1];
			}
		}
	}

	if (storePV) {
		//assert(best_move != MOVE_NONE);
		//assert(IsMoveLegal(&pos, best_move));
		TT_Entry new_entry = CreateTTEntry(search_pos.st->hash, best_move, best_eval, (U8)depth, search_pos.st->static_eval, BOUND_EXACT, 1, search_depth);
		if (tte) {
			*tte = new_entry;
		} else {
			TT_SetEntry(new_entry);
		}
	} else {
		NodeType nt= DONT_EXIST;
		if (best_eval >= beta) {
			nt = BOUND_HIGH;
		} else if (best_eval > alpha) {
			nt = BOUND_EXACT;
		} else {
			nt = BOUND_LOW;
		}

		// don't store move for zero window fail lows
		//assert(zwSearch || best_move != MOVE_NONE);
		TT_Entry new_entry = CreateTTEntry(search_pos.st->hash, best_move, best_eval, (U8)depth, search_pos.st->static_eval, nt, 0, search_depth);
		if (tte) {
			*tte = new_entry;
		} else {
			TT_SetEntry(new_entry);
		}
	}
	// {
	// 	TT_Entry *test_entry = TT_GetEntry(pos.st->hash);
	// 	//assert(pvNode == 0 || test_entry->move != MOVE_NONE);
	// 	assert(test_entry->depth == depth);
	// 	assert(test_entry->move == best_move);
	// 	assert(TT_GetNodeType(test_entry) == nt);
	// 	assert(TT_IsPvNode(test_entry) == is_pv);
	// 	assert(test_entry->eval == best_eval);
	// }
	//}
	// if (best_eval >= beta) {
	// 	return beta;
	// }
	return best_eval;
}