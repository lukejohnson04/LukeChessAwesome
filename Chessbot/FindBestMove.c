#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"

#include <stdio.h>
#include <stdlib.h>

const int max_depth = 6;



#define TT_TABLE_SIZE 10000000

// hash table
static struct {
	MoveEntry positions[TT_TABLE_SIZE];
} tt;


void InitTranspositionTable() {
	memset(tt.positions, 0ULL, sizeof(MoveEntry) * TT_TABLE_SIZE);
	printf("Transposition table size: %jd MB\n", (TT_TABLE_SIZE * sizeof(MoveEntry)) / 1000000);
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
	MoveEntry best = { position->hash, 0, -INF, 0, 0 };
	U16 depth;
	target_depth = 6;
	for (depth = 1; depth <= target_depth; depth++) {
		// sort best moves
		best = NegaMax(position, depth, maximizing_player, alpha, beta, 2);
	}
	return best;
}


void OrderMoves(Moves* moves, Position *position, U16 best_move) {
	int evals[218] = { 0 };
	int start_ind = 0;
	if (best_move && moves->count > 1) {
		U16 temp = moves->moves[0];
		moves->moves[0] = best_move;
		AddMove(moves, temp);
		start_ind = 1;
	}
	for (int i = start_ind; i < moves->count; i++) {
		U16 move = moves->moves[i];
		if (move == best_move || !IsMoveLegal(position, move)) {
			RemoveMove(moves, i);
			i--;
			continue;
		}
	
		int eval = 0;

		// all this code is adding heuristics to never-before-searched nodes
		if (position->last_move != 0 && to_sqr(move) == to_sqr(position->last_move)) {
			// recaptures
			eval += 4000;
		}
		else if (position->colorBB[!position->turn] & square_bb(to_sqr(move))) {
			// captures
			eval += 3500;
		}
		// checks
		// note: this doesn't ACTUALLY check for if it gives check or not. it literally only checks for direct attacks
		PieceType pt = PositionGetPiece(position, from_sqr(move));
		int gives_check = does_piece_attack_square(position, pt, to_sqr(move), position->king_squares[!position->turn]);
		if (gives_check) {
			eval += 3000;
		}

		evals[i] = eval;
		int iter = i;
		while (iter > 1 && evals[iter] > evals[iter-1]) {
			evals[iter] = evals[iter - 1];
			evals[iter - 1] = eval;
			moves->moves[iter] = moves->moves[iter - 1];
			moves->moves[iter - 1] = move;
		}
	}
}


MoveEntry NegaMax(Position* position, U16 depth, int maximizing_player, int alpha, int beta, int extensions_left) {
	MoveEntry res = { position->hash, 0, 0, depth, position->last_move };
	MoveEntry prev = GetHashEntry(position->hash);
	U16 best_move = 0;
	int seen = SeenBefore(position->hash);
	if (seen) {
		if (prev.depth > depth || prev.searched == 2 || (prev.searched && prev.depth >= depth)) {
			return prev;
		}
		if (prev.searched) {
			best_move = prev.move;
		}
	}

	// think about it... with iterative deepening, im generating EVERY move for EVERY position
	// at EVERY depth level... thats a lot of repitition.
	// On top of that I'm also doing all these checks and then resorting the entire array every time.
	// It would be much better to hash an array or pointer or something
	Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
	//PositionRemoveIllegalMoves()
	OrderMoves(&moves, position, best_move);

	if (moves.count == 0) {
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
	res.move = moves.moves[0];


	int max_eval = -INF;
	for (int ind = 0; ind < moves.count; ind++) {
		U16 move = moves.moves[ind];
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
		MoveEntry node = NegaMax(&copy, depth - 1, !maximizing_player, -beta, -alpha, extensions_left);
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
	res.searched = 1;
	SetHashEntry(position->hash, res);
	return res;
}