#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"
#include "Transposition.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#define FINISHED_EVALUATING_DEPTH 254
#define NULL_PRUNE_DEPTH 3

#define LMR_REDUCTION_LIMIT 3
#define LMR_FULL_DEPTH_MOVES 3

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

static inline int score_move(Position *position, U16 move, U16 prev_best);
static inline void quicksort(move_order_node* scores, Moves *moves, int first, int last);
static void OrderMoves(Moves* moves, Position *position, U16 prev_best);
static inline int NegaMax(Position* position, U8 depth, int alpha, int beta);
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


void PrintMoveStack(Position *pos) {
	PositionState *it = pos->st;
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
	//memset(history_moves, 0, 2*6*64 * sizeof(int));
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

void SearchDebug(Position *pos) {
	Moves moves = PositionGenerateMoves(pos, pos->turn);
	OrderMoves(&moves, pos, 0);
}



static int gs;

inline void IterativeDeepSearch(Position* position, U32 white_time_ms, U32 black_time_ms) {
	// reset data structures
	memset(killer_moves, 0, 256*3 * sizeof(U16));
	memset(history_moves, 0, 2*7*64 * sizeof(int));
	memset(pv_length, 0, 256 * sizeof(int));

	int eval=INF;
	U8 depth;
	stopped = 0;
	// it takes like 2 seconds to do depth 6, but only like 10 seconds to do depth 8... WTF?!?!
	//return NegaMax(position, target_depth, maximizing_player, -INF, INF, 2, 0);
	//Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	collisions = 0;
	retrievals = 0;
	total_searched = 0;
	transpositions=0;
	ply=0;
	gs = GetGamestate(position);
	// search length
	timer_enabled = 1;

	double time_left = (double)(position->turn == WHITE ? white_time_ms : black_time_ms) / 1000.0;
	time_max = time_left / 20.0;
	// allocate less time if you've seen the move before
	// TT_Entry tt = TT_GetEntry(position->hash);
	// if (tt.key == position->hash && tt.depth >= 10) {
	// 	time_max /= 2.0;
	// }
	// allocate less time if they're playing the primary variation
	// if (position->st->last_move && position->st->last_move == pv_table[0][1]) {
	// 	time_max /= 1.5;
	// }

	//time_max = 2000;

	int target_depth = 128;
	int alpha = -INF;
	int beta = INF;
	start = clock();
	printf("Game state: %d\n", gs);
	evaluated_positions = 0;
	int missed_windows=0;
	// U16 best_move = 0;
	// TT_Entry tt = TT_GetEntry(position->hash);
	// if (tt.key == position->hash) {
	// 	best_move = tt.move;
	// } else {
	// 	best_move = pv_table[0][0];
	// }
	// TT_Entry *prev = TT_GetEntry(position->st->hash);
	// if (prev) {
	// 	depth = prev->depth;
	// } else {
	// 	depth = 0;
	// }
	depth=1;
	memset(pv_table, 0, 256 * 256 * sizeof(U16));
	memset(pv_length, 0, sizeof(pv_length));
	//U16 prev_move;
	for (; depth <= target_depth; depth++) {
		if (stopped) {
			break;
		}
		// sort best moves
		clock_t start_this_iter = clock();
		
		search_depth = depth;
		alpha = -INF;
		beta = INF;
		// prev_move = best_move;
	 	eval = NegaMax(position, depth, alpha, beta);
		// todo: if a decisive result is obtained, cancel the search immediately
		// this is easy for mates (just check eval near INF) but needs a flag for draws
		// Things to implement before aspiration window
		// 1. More robust eval (less change from move to move)
		// if (eval <= alpha || eval >= beta) {
		// 	alpha = -INF;
		// 	beta = INF;
		// 	depth--;
		// 	missed_windows++;
		// 	// if you happen to miss the window, allocate a little more time if possible
		// 	clock_t end = clock();
		// 	double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
		// 	if (missed_windows == 1 && time_used_total < time_left / 20.0) {
		// 		time_max += time_left/40.0;
		// 	}
		// 	continue;
		// }
		// if (missed_windows < 2) {
		// 	alpha = eval - 500;
		// 	beta = eval + 500;
		// } else {
		// 	alpha = -INF;
		// 	beta = INF;
		// }

		// best_move = TT_GetEntry(position->hash).move;

		if (eval >= INF_FLOOR) {
			printf("Found mate in %d\n", (INF - eval)/2);
			break;
		}
		// printf("Search depth %d: assume ", depth);
		// if (bmove == 0) {
		// 	printf("none");
		// } else {
		// 	output_move_str(bmove);
		// }
		printf("info cp %d 	depth %d 	move count %d	nodes searched %d	", eval, depth, pv_length[0], total_searched);
		//printf("len: %d\n", pv_length[0]);
		for (int ind=0; ind<pv_length[0]; ind++) {
			output_move_str(pv_table[0][ind]);
			printf(" ");
		}
		printf("\n");
		// printf(" -- best: ");
		// output_move_str(TT_GetEntry(position->hash).move);
		// printf(" %d - %d nodes\n", position->turn == BLACK ? -eval : eval, total_searched);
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
	printf("Had %d hash collisions out of %d retrievals\n", collisions, retrievals);
	printf("Had %d transpositions\n", transpositions);
	printf("Best move has eval: %d\n", position->turn == WHITE ? eval : -eval);
	printf("Missed windows: %d\n", missed_windows);
	printf("Best line: ");
	for (int ind=0; ind<depth-1; ind++) {
		output_move_str(pv_table[0][ind]);
		printf(" ");
	}
	printf("\n");
	if (TT_GetEntry(position->st->hash)->move != pv_table[0][0]) {
		printf("FUCKYFUCKY!!!!!!\n");
	}
	BestMoveOutput(pv_table[0][0]);
}


static inline int score_move(Position *position, U16 move, U16 prev_best) {
	// if its primary variation put it first
	if (move == pv_table[0][ply]) {
		return INF;
	}

	if (move == prev_best) {
		return 65000;
	}

	// capture
	if (get_bit(position->pieceBB[ANY],to_sqr(move))) {
		int capture_score = MVV_LVA[PositionGetPiece(position, to_sqr(move))][PositionGetPiece(position, from_sqr(move))];
		return capture_score + 50000;
	}
	// killer moves
	if (move == killer_moves[ply][0] || move == killer_moves[ply][1] || move == killer_moves[ply][2]) {
		return 30000;
	}
	return history_moves[position->turn][PositionGetPiece(position, from_sqr(move))][to_sqr(move)];
}



static inline int move_compare_maximize(const void* a, const void* b) {
	const move_order_node *A = a, *B = b;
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



static void OrderMoves(Moves* moves, Position *position, U16 prev_best) {
	move_order_node move_scores[moves->count];

	for (int ind=0; ind<moves->count; ind++) {
		move_scores[ind].move = moves->moves[ind];
		move_scores[ind].score = score_move(position, moves->moves[ind], prev_best);
	}
	//quicksort(move_scores, moves, 0, moves->count-1);
	// for (int ind=0;ind<moves->count;ind++) {
	// 	output_move_str(move_scores[ind].move);
	// 	printf(" %d\n", move_scores[ind].score);
	// }
	qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
	for (int ind=0; ind<moves->count; ind++) {
		moves->moves[ind] = move_scores[ind].move;
		//output_move_str(moves->moves[ind]);
		//printf(" %d\n", move_scores[ind].score);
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


static inline int read_hash_entry(TT_Entry *previous_results, int alpha, int beta) {
	if (previous_results->type == PV_NODE) {
		return previous_results->eval;
	} else if (previous_results->type == CUT_NODE && previous_results->eval >= beta) {
		return beta;
	} else if (previous_results->type == ALL_NODE && previous_results->eval <= alpha) {
		return alpha;
	}
	return EVAL_DONT_EXIST;
}


static inline int Quiescence(Position *position, int alpha, int beta) {
	int eval = FlatEvaluate(position);
	
	if (eval >= beta) {
		return beta;
	}
	// const int safety_margin = 350;
	// const int swing = 9000+safety_margin;
	// // // big swing - doesnt account for promotions bear in mind
	// if (eval + swing < alpha) {
	// 	return alpha;
	// }

	if (eval > alpha) {
		alpha = eval;
	}

	Moves moves = PositionGenerateMoves(position, position->turn);
	//OrderMoves(&moves, position, 0);
	for (int ind=0; ind<moves.count; ind++) {
		U16 move = moves.moves[ind];
		// only search captures
		if (position->board[to_sqr(move)] == ANY) {
			continue;
		}
		PositionMakeMove(position, move);
		ply++;
		eval = -Quiescence(position, -beta, -alpha);
		PositionUnmakeMove(position);
		ply--;
		if (eval >= beta) {
			return beta;
		}
		if (eval > alpha) {
			alpha = eval;
		}
	}
	return alpha;
}


static inline int NegaMax(Position* position, U8 depth, int alpha, int beta) {
	U16 best_move=0;
	NodeType hash_flag = ALL_NODE;
	check_time();
	// static evaluation
	pv_length[ply] = ply;
	if (depth == 0) {
		return Quiescence(position, alpha, beta);
	}

	int pvNode = (beta - alpha > 1);
	TT_Entry *previous_search_results = TT_GetEntry(position->st->hash);
	if (previous_search_results) {
		if (IsRepitition(position)) {
			return 0;
		}
	 	if (previous_search_results->depth >= depth) {
			int prev_eval = read_hash_entry(previous_search_results, alpha, beta);
			if (prev_eval != EVAL_DONT_EXIST) {
				transpositions++;
				return prev_eval;
			}
		}
		best_move = previous_search_results->move;
	}

	total_searched++;
	// null move pruning
	if (gs != ENDGAME && depth >= NULL_PRUNE_DEPTH && position->st->is_check==0 && ply) {
		// pass the turn
		PositionSwitchTurn(position);
		ply++;
		int ep = position->st->en_passant_square;
		if (ep) {
			position->st->hash ^= ZHashGetRandEnPassant(ep % 8);
		}
		PositionState new_state = *position->st;
		// position state variables that explicitly don't carry over
		new_state.en_passant_square = 0;
		new_state.last_move = NULL_MOVE;
		new_state.captured = 0;
		new_state.captured_piece = ANY;
		new_state.blockers_for_king[position->turn] = CalculateBlockers(position, position->turn);
		position->st++;
		*position->st = new_state;
		// make this dynamic range
		// (depth-NULL_PRUNE_DEPTH)/3 + 
		int R = (depth-NULL_PRUNE_DEPTH)/3 + 2;
		int nullmove_eval = -NegaMax(position, depth-1 - R, -beta, -beta + 1);

		PositionSwitchTurn(position);
		if (ep) {
			position->st->hash ^= ZHashGetRandEnPassant(ep % 8);
		}
		position->st--;
		ply--;
		if (stopped) {
			return 0;
		}
		if (nullmove_eval >= beta) {

			return beta;
		}
	}

	Moves moves = PositionGenerateMoves(position, position->turn);
	// mate or stalemate
	if (moves.count == 0) {
		if (position->st->is_check) {
			return -INF + ply;
		} else {
			return 0;
		}
	}
	
	OrderMoves(&moves, position, best_move);
	// actual search
	for (int ind=0; ind<moves.count; ind++) {
		U16 move = moves.moves[ind];
		PositionMakeMove(position, move);
		ply++;
		int was_capture = position->st->captured;

		int score;
		int search_depth = depth-1;
		if (ind == 0) {
			// pvs
			score = -NegaMax(position, search_depth, -beta, -alpha);
		} else {
			// late move reductions
			if (depth >= LMR_REDUCTION_LIMIT && ind >= LMR_FULL_DEPTH_MOVES && was_capture == 0) {
				int R=1;
				// Reduce
				if (depth >= 6) {
				 	R = depth/3;
				}
				// if (previous_search_results && previous_search_results->type == CUT_NODE) {
				// 	R++;
				// }
				search_depth = depth-1-R;
				score = -NegaMax(position, search_depth, -alpha-1, -alpha);
			} else {
				score = alpha+1;
			}
			// pv search failed!
			if (score > alpha) {
				// full depth null window search
				search_depth = depth-1;
				score = -NegaMax(position, search_depth, -alpha-1, -alpha);
				if (score > alpha && score < beta) {
					// this means a subsequent move is likely better than the pv node, so we need to do a full search.
					score = -NegaMax(position, search_depth, -beta, -alpha);
				}
			}
		}

		PositionUnmakeMove(position);
		ply--;
		if (stopped) {
			return 0;
		}

		if (score > alpha) {
			if (was_capture == 0) {
				history_moves[position->turn][PositionGetPiece(position, from_sqr(move))][to_sqr(move)] += depth*depth;
			}
			pv_table[ply][ply] = move;
			// copy table upwards
			// I got no idea what this does lol
			for (int next_ply=ply+1; next_ply < pv_length[ply+1]; next_ply++) {
				pv_table[ply][next_ply] = pv_table[ply + 1][next_ply];
			}
			pv_length[ply] = pv_length[ply+1];
			// best move we've found - record it!
			hash_flag = PV_NODE;
			alpha = score;
			best_move = move;

			// fail hard
			if (score >= beta) {
				// opponent has a good response!
				TT_Entry te = CreateTTEntry(position->st->hash, move, beta, depth, CUT_NODE);
				TT_SetEntry(te);
				if (was_capture == 0) {
					killer_moves[ply][2] = killer_moves[ply][1];
					killer_moves[ply][1] = killer_moves[ply][0];
					killer_moves[ply][0] = move;
				}
				return beta;
			}
		}
	}
	// fails low
	TT_Entry tt = CreateTTEntry(position->st->hash, best_move, alpha, depth, hash_flag);
	TT_SetEntry(tt);
	return alpha;
}