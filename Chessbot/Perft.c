#include "Perft.h"
#include "Position.h"

#define debug

static U64 captures = 0ULL;
static U64 en_passant = 0ULL;
static U64 castles = 0ULL;
static U64 promotions = 0ULL;
static U64 checks = 0ULL;
static U64 double_checks = 0ULL;
static U64 checkmates = 0ULL;
static U64 stalemates = 0ULL;


static U64 helper(Position* pos, int depth) {
	U64 nodes = 0ULL;
	Moves moves = PositionGenerateMoves(pos, pos->turn);
#ifdef debug
	if (depth == 0) {
		if (moves.count == 0) {
			if (pos->st->is_check) {
				checkmates++;
			} else {
				stalemates++;
			}
		}
		if (pos->st->is_check) {
			checks++;
			if (pos->st->is_check == 2) {
				double_checks++;
			}
		}
		U16 special = get_special_type(pos->st->last_move);
		if (special == EN_PASSANT) {
			en_passant++;
		} if (pos->st->captured) {
			captures++;
		}
		if (special == CASTLING) {
			castles++;
		}
		if (special == PROMOTION) {
			promotions++;
		}
		return 1ULL;
#else
	if (depth == 1) {
		return moves.count;
#endif
	}
	
	for (int i = 0; i < moves.count; i++) {
		U16 move = moves.moves[i];
		// only count special params on leaf nodes
		PositionMakeMove(pos, move);
		nodes += helper(pos, depth - 1);
		PositionUnmakeMove(pos);
	}
	return nodes;
}


U64 Perft(Position *pos, int depth, int output) {
	captures = 0ULL;
	en_passant = 0ULL;
	castles = 0ULL;
	promotions = 0ULL;
	checks = 0ULL;
	double_checks = 0ULL;
	checkmates = 0ULL;
	stalemates = 0ULL;

	U64 total = helper(pos, depth);

	if (output) {
		printf("Captures:			%lld\n", captures);
		printf("Castles:			%lld\n", castles);
		printf("Promotions:			%lld\n", promotions);
		printf("En passant:			%lld\n", en_passant);
		printf("Checks:				%lld\n", checks);
		printf("Double checks:			%lld\n", double_checks);
		printf("Checkmates:			%lld\n", checkmates);
		printf("Stalemates:			%lld\n", stalemates);
		printf("Total:					%lld\n\n", total);
	}
	return total;
}