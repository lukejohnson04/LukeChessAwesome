#include "Perft.h"
#include "Position.h"
#include "Transposition.h"
#include <assert.h>

static U64 captures = 0ULL;
static U64 en_passant = 0ULL;
static U64 castles = 0ULL;
static U64 promotions = 0ULL;
static U64 checks = 0ULL;
static U64 double_checks = 0ULL;
static U64 checkmates = 0ULL;
static U64 stalemates = 0ULL;


static U64 helper(Position* pos, int depth, MoveType type, int verify) {
	if (verify) {
		if (verify == 2) {
			TT_Entry *tte = TT_GetEntry(pos->st->hash);
			if (tte == NULL) {
				DebugOutputPosition(pos);
				printf("TT entry doesn't exist!\n");
				assert(0);
			}
		} else if (verify == 1) {
			TT_SetEntry(pos->st->hash,pos->st->last_move,0,(U8)depth,BOUND_EXACT);
		}
	}
	U64 nodes = 0ULL;
	Moves moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_NORMAL);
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
	}
	if (depth == 1 && verify==0) {
		return moves.count;
		// Moves special = PositionGenerateMoves(pos, pos->turn, type);
		// if (pos->st->is_check) {
		// 	for (int ind=0; ind<special.count; ind++) {
		// 		U16 move = special.moves[ind];
		// 		if (PositionGetPiece(pos, to_sqr(move)) == ANY && get_special_type(move) != EN_PASSANT) {
		// 			RemoveMove(&special, ind);
		// 			ind--;
		// 		}
		// 	}
		// }
		// if (cnt != special.count) {
		// 	DebugOutputPosition(pos);
		// 	printf("Error! Mismatch. Normal move gen generated %d captures. Captures only generated %d captures.\n", cnt, special.count);
		// 	printf("Normal Moves:\n");
		// 	DebugMoves(moves);
		// 	printf("\nSpecial Moves:\n");
		// 	DebugMoves(special);
		// 	exit(0);
		// }
		//return special.count;
		//captures+=m_captures.count;
		// return moves.count;
	}
	
	for (int i = 0; i < moves.count; i++) {
		U16 move = moves.moves[i];
		// only count special params on leaf nodes
		PositionMakeMove(pos, move);
		nodes += helper(pos, depth - 1, type, verify);
		PositionUnmakeMove(pos);
	}
	return nodes;
}


U64 Perft(Position *pos, int depth, int output, MoveType type, int verify) {
	captures = 0ULL;
	en_passant = 0ULL;
	castles = 0ULL;
	promotions = 0ULL;
	checks = 0ULL;
	double_checks = 0ULL;
	checkmates = 0ULL;
	stalemates = 0ULL;

	U64 total = helper(pos, depth, type, verify);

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