#include "Perft.h"
#include "Position.h"

static U64 helper(Position* pos, int depth, U64 *captures, U64 *en_passant, U64 *castles, U64 *promotions, U64 *checks, U64 *double_checks, U64 *checkmates, U64 *stalemates) {
	U64 nodes = 0ULL;
	Moves moves = PositionGenerateMoves(pos, pos->turn);
	PositionRemoveIllegalMoves(pos, &moves);
	if (depth == 0) {
		if (moves.count == 0) {
			if (pos->is_check) {
				(*checkmates)++;
			} else {
				(*stalemates)++;
			}
		}
		if (pos->is_check) {
			(*checks)++;
			if (pos->is_check == 2) {
				(*double_checks)++;
			}
		}
		return 1ULL;
	}

	for (int i = 0; i < moves.count; i++) {
		U16 move = moves.moves[i];
		Position copy;
		memcpy(&copy, pos, sizeof(Position));
		// only count special params on leaf nodes

		PositionMakeMove(&copy, move);
		if (depth == 1) {
			U16 special = get_special_type(move);
			if ((pos->pieceBB[ANY] & square_bb(to_sqr(move))) || special == EN_PASSANT) {
				(*captures)++;
			}
			if (special == CASTLING) {
				(*castles)++;
			} if (special == EN_PASSANT) {
				(*en_passant)++;
			} if (special == PROMOTION) {
				(*promotions)++;
			}
		}
		nodes += helper(&copy, depth - 1, captures, en_passant, castles, promotions, checks, double_checks, checkmates, stalemates);
	}
	return nodes;
}


U64 Perft(Position *pos, int depth) {
	U64 captures = 0ULL;
	U64 en_passant = 0ULL;
	U64 castles = 0ULL;
	U64 promotions = 0ULL;
	U64 checks = 0ULL;
	U64 double_checks = 0ULL;
	U64 checkmates = 0ULL;
	U64 stalemates = 0ULL;
	U64 total = helper(pos, depth, &captures, &en_passant, &castles, &promotions, &checks, &double_checks, &checkmates, &stalemates);

	printf("Captures:		%d\n", captures);
	printf("Castles:		%d\n", castles);
	printf("Promotions:		%d\n", promotions);
	printf("En passant:		%d\n", en_passant);
	printf("Checks:			%d\n", checks);
	printf("Double checks:		%d\n", double_checks);
	printf("Checkmates:		%d\n", checkmates);
	printf("Stalemates:		%d\n", stalemates);
	printf("Total:			%d\n\n", total);
}