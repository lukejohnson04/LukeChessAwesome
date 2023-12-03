#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>

const int max_depth = 6;



#define TT_TABLE_SIZE 10000000

// hash table
static struct {
	// two million positions - 160 mb
	MoveEntry positions[TT_TABLE_SIZE];
} tt;


void InitTranspositionTable() {
	memset(tt.positions, 0ULL, sizeof(MoveEntry) * TT_TABLE_SIZE);
}



static inline void SetHashEntry(U64 hash, MoveEntry mv) {
	tt.positions[hash % TT_TABLE_SIZE] = mv;
}

static inline MoveEntry GetHashEntry(U64 hash) {
	return tt.positions[hash % TT_TABLE_SIZE];
}

static inline int SeenBefore(U64 hash) {
	if ((U64)&tt.positions[hash % TT_TABLE_SIZE] == 0ULL) {
		return 0;
	}
	return 1;
}


static inline int me_compare_maximize(const void* a, const void* b) {
	const MoveEntry* va = (MoveEntry*)a;
	const MoveEntry* vb = (MoveEntry*)b;
	return vb->eval - va->eval;
}

static inline int me_compare_minimize(const void* a, const void* b) {
	const MoveEntry* va = (MoveEntry*)a;
	const MoveEntry* vb = (MoveEntry*)b;
	return va->eval - vb->eval;
}




MoveEntry IterativeDeepSearch(Position* position, U16 target_depth, int maximizing_player) {
	int alpha = -INF;
	int beta = INF;
	MoveEntry best = { 0ULL, 0, -INF, 0, 0 };
	U16 depth;
	target_depth = 6;
	for (depth = 1; depth <= target_depth; depth++) {
		// sort best moves
		best = NegaMax(position, depth, maximizing_player, alpha, beta, 2);
	}
	return best;
}




MoveEntry NegaMax(Position* position, U16 depth, int maximizing_player, int alpha, int beta, int extensions_left) {
	MoveEntry res = { position->hash, 0, 0, depth, position->last_move };
	MoveEntry prev = GetHashEntry(position->hash);
	U16 bestmove = 0;
	int seen = SeenBefore(position->hash);
	if (seen) {
		if (prev.searched == 2 || (prev.searched && prev.depth >= depth)) {
			return prev;
		}
		if (prev.searched) {
			bestmove = prev.move;
		}
	}

	// think about it... with iterative deepening, im generating EVERY move for EVERY position
	// at EVERY depth level... thats a lot of repitition.
	// On top of that I'm also doing all these checks and then resorting the entire array every time.
	// It would be much better to hash an array or pointer or something
	Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	
	MoveEntry children[218] = { 0 };
	int legal_moves = 0;
	// sort moves based on how likely they are to be best
	{
		for (int i = 0; i < moves.count; i++) {
			U16 move = moves.moves[i];
			if (!IsMoveLegal(position, move)) {
				continue;
			}
			MoveEntry n_entry = { 0ULL, 0, 0, 0, move };
			if (move == bestmove) {
				n_entry.eval = INF;
				goto sort_move;
			}
			// all this code is adding heuristics to never-before-searched nodes
			if (position->last_move != 0 && to_sqr(move) == to_sqr(position->last_move)) {
				// recaptures
				n_entry.eval += 4000;
			} else if (position->colorBB[!position->turn] & square_bb(to_sqr(move))) {
				// captures
				n_entry.eval += 3500;
			}
			// checks
			// note: this doesn't ACTUALLY check for if it gives check or not. it literally only checks for direct attacks
			PieceType pt = PositionGetPiece(position, from_sqr(move));
			int gives_check = does_piece_attack_square(position, pt, to_sqr(move), position->king_squares[!position->turn]);
			if (gives_check) {
				n_entry.eval += 3000;
			}
		sort_move:
			children[legal_moves] = n_entry;
			legal_moves++;

			int iter = legal_moves - 1;
			while (iter > 0 && children[iter].eval > children[iter-1].eval) {
				// swap with left node until its smaller or reaches end
				MoveEntry temp = children[iter];
				children[iter] = children[iter - 1];
				children[iter - 1] = temp;
				iter--;
			}
		}
	}

	if (legal_moves == 0) {
		if (position->is_check) {
			res.eval = -INF + 100 - depth;
		}
		else {
			res.eval = 0;
		}
		res.searched = 2;
		SetHashEntry(position->hash, res);
		return res;
	} if (depth == 0) {
		res.eval = FlatEvaluate(position);
		res.searched = 1;
		SetHashEntry(position->hash, res);
		return res;
	}
	res = children[0];


	int max_eval = -INF;
	for (int ind = 0; ind < legal_moves; ind++) {
		MoveEntry *node = &children[ind];
		U16 move = node->move;
		Position copy = *position;
		PositionMakeMove(&copy, move);
		
		// hash the node before negamax so when called recursively
		// we know we've seen the position before

		// just disable extensions for now until we have depth incrementing instead of decrementing

		// check extensions (both giving and receiving) extend as long as possible
		//if (depth == 1 && extensions_left > 0 && (copy.is_check || position->is_check)) {
		//	node = NegaMax(&copy, depth, !maximizing_player, -beta, -alpha, extensions_left-1);
		//} else if (depth == 1 && extensions_left > 0 && position->board[to_sqr(move)]) {
		//	// check extensions
		//	node = NegaMax(&copy, depth, !maximizing_player, -beta, -alpha, extensions_left-1);
		//} else {
		
		MoveEntry temp_entry = { copy.hash, 0, 0, 0, move };
		SetHashEntry(copy.hash, temp_entry);
		*node = NegaMax(&copy, depth - 1, !maximizing_player, -beta, -alpha, extensions_left);
		node->eval *= -1;
		//printf("New best move: %d to %d\tEval: %d\n", from_sqr(move), to_sqr(move), res.eval);
		if (node->eval > max_eval) {
			max_eval = node->eval;
			res.eval = max_eval;
			res.move = move;
		}
		
		alpha = MAX(alpha, node->eval);
		if (alpha >= beta) {
			break;
		}
	}
	res.searched = 1;
	SetHashEntry(position->hash, res);
	return res;
}