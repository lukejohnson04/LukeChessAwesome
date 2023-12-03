#include "Perft.h"
#include "Position.h"

static U64 helper(Position* pos, int depth, U64 *captures, U64 *en_passant, U64 *castles, U64 *promotions, U64 *checks, U64 *double_checks, U64 *checkmates, U64 *stalemates) {
	U64 nodes = 0ULL;
	Moves moves = PositionGenerateMoves(pos, pos->turn);
	if (depth == 0) {
		PositionRemoveIllegalMoves(pos, &moves);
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
		U16 special = get_special_type(pos->last_move);
		if (special == EN_PASSANT) {
			(*en_passant)++;
			(*captures)++;
		}
		else if (special == CASTLING) {
			(*castles)++;
		}
		else if (special == PROMOTION) {
			(*promotions)++;
		}
		return 1ULL;
	}

	for (int i = 0; i < moves.count; i++) {
		U16 move = moves.moves[i];
		if (!IsMoveLegal(pos, move)) {
			continue;
		}
		Position copy;
		memcpy(&copy, pos, sizeof(Position));
		// only count special params on leaf nodes

		PositionMakeMove(&copy, move);
		copy.last_move = move;
		if (depth == 1) {
			if (pos->pieceBB[ANY] & square_bb(to_sqr(move))) {
				(*captures)++;
			}
		}
		nodes += helper(&copy, depth - 1, captures, en_passant, castles, promotions, checks, double_checks, checkmates, stalemates);
	}
	return nodes;
}


U64 Perft(Position *pos, int depth, int output) {
	U64 captures = 0ULL;
	U64 en_passant = 0ULL;
	U64 castles = 0ULL;
	U64 promotions = 0ULL;
	U64 checks = 0ULL;
	U64 double_checks = 0ULL;
	U64 checkmates = 0ULL;
	U64 stalemates = 0ULL;
	U64 total = helper(pos, depth, &captures, &en_passant, &castles, &promotions, &checks, &double_checks, &checkmates, &stalemates);

	if (output) {
		printf("Captures:		%jd\n", captures);
		printf("Castles:		%jd\n", castles);
		printf("Promotions:		%jd\n", promotions);
		printf("En passant:		%jd\n", en_passant);
		printf("Checks:			%jd\n", checks);
		printf("Double checks:		%jd\n", double_checks);
		printf("Checkmates:		%jd\n", checkmates);
		printf("Stalemates:		%jd\n", stalemates);
		printf("Total:			%jd\n\n", total);
	}
	return total;
}