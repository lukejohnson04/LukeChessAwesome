#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"
#include "Transposition.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FINISHED_EVALUATING_DEPTH 254
#define NULL_PRUNE_DEPTH 3

#define LMR_REDUCTION_LIMIT 5
#define LMR_FULL_DEPTH_MOVES 4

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


static inline int score_move(Position *position, U16 move, U16 pv_move);
static void OrderMoves(Moves* moves, Position *position);
static inline SearchNode NegaMax(Position* position, U8 depth, int alpha, int beta);
static int ply=0;

int MVV_LVA[7][7];

U16 killer_moves[2][256];
// history moves are moves that could potentially be good in many positions
// for example there could be many positions where Ng5 is a great move, so
// when we first calculate it as good and it surpasses alpha, we store it in
// here.
int history_moves[2][7][64];



void SearchSystemInit() {
	for (PieceType victim=PAWN; victim<=QUEEN; victim++) {
		for (PieceType aggressor=PAWN; aggressor<=KING; aggressor++) {
			int diff = get_piece_value(victim) - get_piece_value(aggressor);
			MVV_LVA[victim][aggressor] = diff;
		}
	}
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


SearchNode IterativeDeepSearch(Position* position, U8 target_depth) {
	// reset data structures
	memset(killer_moves, 0, 256*2 * sizeof(U16));
	memset(history_moves, 0, 2*6*64 * sizeof(int));


	SearchNode best = CreateSearchNode(0, 0, 0);
	U8 depth;
	stopped = 0;
	// it takes like 2 seconds to do depth 6, but only like 10 seconds to do depth 8... WTF?!?!
	//return NegaMax(position, target_depth, maximizing_player, -INF, INF, 2, 0);
	//Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	collisions = 0;
	total_searched = 0;
	transpositions=0;
	ply=0;
	int gs = GetGamestate(position);
	// search length
	timer_enabled = 0;
	start = clock();
	if (gs == OPENING) {
		time_max = 4.0;
		target_depth = 9;
	} else if (gs == MIDDLEGAME) {
		time_max = 3.0;
		target_depth = 9;
	} else {
		// endgame
		time_max = 2.0;
		target_depth = 50;
		timer_enabled = 1;
	}

	int alpha = -INF;
	int beta = INF;
	printf("Game state: %d\n", gs);
	for (depth = 1; depth <= target_depth; depth++) {
		// sort best moves
		U16 bmove = best.move;
		search_depth = depth;
		alpha = -INF;
		beta = INF;
	 	SearchNode curr = NegaMax(position, depth, alpha, beta);
		// todo: if a decisive result is obtained, cancel the search immediately
		// this is easy for mates (just check eval near INF) but needs a flag for draws
		if (stopped) {
			break;
		}

		best = curr;

		// if (curr.eval <= alpha || curr.eval >= beta) {
		// 	alpha = -INF;
		// 	beta = INF;
		// 	depth--;
		// 	continue;
		// }
		// alpha = best.eval - 500;
		// beta = best.eval + 500;

		printf("Search depth %d: assume ", depth);
		if (best.depth == FINISHED_EVALUATING_DEPTH) {
			if (best.eval >= INF_FLOOR) {
				printf("Found mate in %d: ", (INF - best.eval)/2);
				output_move_str(best.move);
				printf("\n");
			}
			break;
		}
		if (bmove == 0) {
			printf("none");
		} else {
			output_move_str(bmove);
		}
		printf(" -- best: ");
		output_move_str(best.move);
		printf(" %d - %d nodes\n", position->turn == BLACK ? -best.eval : best.eval, total_searched);
	}
	
	printf("Searched %d moves\n", total_searched);
	//printf("Reached depth %d\n", depth);
	//printf("Had %d hash collisions\n", collisions);
	printf("Had %d transpositions\n", transpositions);
	U16 pv_move = TT_GetEntry(position->hash).move;
	if (pv_move != best.move) {
		printf("oh shit!\n");
	} else {
		best.move = pv_move;
	}
	return best;
}


static inline int score_move(Position *position, U16 move, U16 pv_move) {
	// if its primary variation put it first
	if (move == pv_move) {
		return INF;
	}
	
	// capture
	if (get_bit(position->pieceBB[ANY],to_sqr(move))) {
		int val = MVV_LVA[PositionGetPiece(position, to_sqr(move))][PositionGetPiece(position, from_sqr(move))];
		// should we score recaptures more?
		return 40000 + val;
	}
	// killer moves
	if (move == killer_moves[0][ply]) {
		return 10000;
	}
	return history_moves[position->turn][PositionGetPiece(position, from_sqr(move))][to_sqr(move)];
}


typedef struct {
	U16 move;
	int score;
} move_order_node;


static inline int move_compare_maximize(const void* a, const void* b) {
	const move_order_node *A = a, *B = b;
	return (A->score < B->score) - (A->score > B->score);
}


static void OrderMoves(Moves* moves, Position *position) {
	move_order_node move_scores[moves->count];
	U16 pv_move = 0;
	TT_Entry prev_entry = TT_GetEntry(position->hash);
	// this check isnt really necessary but is a good idea ig lol
	if (prev_entry.key == position->hash) {
		pv_move = prev_entry.move;
	}

	for (int ind=0; ind<moves->count; ind++) {
		move_scores[ind].move = moves->moves[ind];
		move_scores[ind].score = score_move(position, moves->moves[ind], pv_move);
	}
	qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
	for (int ind=0; ind<moves->count; ind++) {
		moves->moves[ind] = move_scores[ind].move;
		//output_move_str(moves->moves[ind]);
		//printf(": %d\n", ind, move_scores[ind].score);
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


static inline int ExtensionsUsed(int left) {
	return MAX_CHECK_EXTENSIONS - left;
}


static inline SearchNode read_hash_entry(SearchNode node, TT_Entry previous_results, int alpha, int beta, NodeType *hash_flag, int *exit) {
	node.move = previous_results.move;
	if (previous_results.depth >= node.depth) {
		if (previous_results.type == PV_NODE) {
			node.depth = previous_results.depth;
			node.eval = previous_results.eval;
			*hash_flag = PV_NODE;
			*exit = 1;
			transpositions++;
			return node;
		} else if (previous_results.type == ALL_NODE) {
			if (previous_results.eval <= alpha) {
				node.depth = previous_results.depth;
				node.eval = alpha;
				*hash_flag = ALL_NODE;
				*exit = 1;
				transpositions++;
				return node;
			}
		} else if (previous_results.type == CUT_NODE) {
			if (previous_results.eval >= beta) {
				node.depth = previous_results.depth;
				node.eval = beta;
				*hash_flag = CUT_NODE;
				*exit = 1;
				transpositions++;
				return node;
			}
		}
	}
	return node;
}


static inline SearchNode NegaMax(Position* position, U8 depth, int alpha, int beta) {
	SearchNode res = CreateSearchNode(0, alpha, depth);
	NodeType hash_flag = ALL_NODE;
	check_time();
	TT_Entry previous_search_results = TT_GetEntry(position->hash);
	if (previous_search_results.key == position->hash) {
		int seen_before=0;
		res = read_hash_entry(res, previous_search_results, alpha, beta, &hash_flag, &seen_before);
		if (seen_before) {
			return res;
		}
	}

	// null move pruning
	if (depth >= 3 && position->st->captured == 0 && position->st->is_check==0 && ply) {
		// pass the turn
		PositionSwitchTurn(position);
		int ep = position->st->en_passant_square;
		if (ep) {
			position->hash ^= ZHashGetRandEnPassant(ep % 8);
		}
		PositionState new_state = *position->st;
		// position state variables that explicitly don't carry over
		new_state.en_passant_square = 0;
		new_state.last_move = NULL_MOVE;
		new_state.captured = 0;
		new_state.captured_piece = ANY;
	
		position->st++;
		*position->st = new_state;

		U64 mid_hash=position->hash;
		SearchNode null_prune = NegaMax(position, depth-1 - 2, -beta, -beta + 1);

		PositionSwitchTurn(position);
		if (ep) {
			position->hash ^= ZHashGetRandEnPassant(ep % 8);
		}
		position->st--;
		
		null_prune.eval *= -1;
		if (null_prune.eval >= beta) {
			res.eval = beta;
			// if (null_prune.move && null_prune.depth) {
			// 	TT_Entry te = CreateTTEntry(mid_hash, null_prune.move, null_prune.eval, null_prune.depth, PV_NODE);
			// 	TT_SetEntry(te);
			// }
			// if (null_prune.depth) {
			TT_Entry cte = CreateTTEntry(position->hash, NULL_MOVE, null_prune.eval, null_prune.depth, CUT_NODE);
			TT_SetEntry(cte);
			// }
			return res;
		}
	}

	Moves moves = PositionGenerateMoves(position, position->turn);
	total_searched++;
	// mate or stalemate
	if (moves.count == 0) {
		if (position->st->is_check) {
			res.eval = -INF + (search_depth - depth);
		} else {
			res.eval = 0;
		}
		return res;
	}

	// static evaluation
	if (depth == 0) {
		res.eval = FlatEvaluate(position);
		return res;
	}
	
	OrderMoves(&moves, position);
	// actual search
	for (int ind=0; ind<moves.count; ind++) {
		U16 move = moves.moves[ind];
		PositionMakeMove(position, move);
		ply++;
		SearchNode node;
		if (ind == 0) {
			// full depth search
			node = NegaMax(position, depth-1, -beta, -alpha);
			node.eval *= -1;
		} else {
			// Late move reduction
			// If LMR, do narrow search, otherwise, do full search
			if (depth >= LMR_REDUCTION_LIMIT && ind >= LMR_FULL_DEPTH_MOVES &&
				position->st->is_check == 0 && position->st->captured == 0) {
				
				node = NegaMax(position, depth-2, -alpha-1, -alpha);
				node.eval *= -1;
			} else {
				node.eval = alpha+1;
			}
			// PV Search failed!
			if (node.eval > alpha) {
				// Once you find a good move, the goal is now to prove the rest of the moves are bad
				// That way we can extremely quickly rule out every move that's worse. If we find one
				// that's better, we do a full search of that instead.
				node = NegaMax(position, depth-1, -alpha-1, -alpha);
				node.eval *= -1;
				if (node.eval > alpha && node.eval < beta) {
					// full search if all fails
					node = NegaMax(position, depth-1, -beta, -alpha);
					node.eval *= -1;
				}
			}
		}
		//U64 hash_after_move = position->hash;
		PositionUnmakeMove(position);
		ply--;
		// fail hard
		if (node.eval >= beta) {
			// opponent has a good response!
			// TODO:
			// if it's not a capture add it to history moves for opponent
			killer_moves[0][ply] = move;
			TT_Entry te = CreateTTEntry(position->hash, move, beta, depth, CUT_NODE);
			TT_SetEntry(te);
			res.eval = beta;
			return res;
		} if (node.eval > alpha) {
			history_moves[position->turn][PositionGetPiece(position, from_sqr(move))][to_sqr(move)] += depth*depth;

			// best move we've found - record it!
			hash_flag = PV_NODE;
			alpha = node.eval;
			res.eval = alpha;
			res.move = move;
		}
	}
	// fails low
	res.eval = alpha;
	TT_Entry tt = CreateTTEntry(position->hash, res.move, res.eval, depth, hash_flag);
	TT_SetEntry(tt);
	return res;
}