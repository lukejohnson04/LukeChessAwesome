#pragma once

static U64 perft_captures = 0ULL;
static U64 perft_en_passant = 0ULL;
static U64 perft_castles = 0ULL;
static U64 perft_promotions = 0ULL;
static U64 perft_checks = 0ULL;
static U64 perft_double_checks = 0ULL;
static U64 perft_checkmates = 0ULL;
static U64 perft_stalemates = 0ULL;

template<Color turn>
static U64 helper(Position* pos, int depth) {
	constexpr Color them = !turn;

	U64 nodes = 0ULL;
	Moves moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,turn>(pos);
	// if (pos->turn == WHITE) {
		// moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,turn>(pos);
	// } else {
	    //	moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,turn>(pos);
	// }

	// if (depth == 0) {
	// 	if (moves.count == 0) {
	// 		if (pos->st->is_check) {
	// 			checkmates++;
	// 		} else {
	// 			stalemates++;
	// 		}
	// 	}
	// 	if (pos->st->is_check) {
	// 		checks++;
	// 		if (pos->st->is_check == 2) {
	// 			double_checks++;
	// 		}
	// 	}
	// 	U16 special = get_special_type(pos->st->last_move);
	// 	if (special == EN_PASSANT) {
	// 		en_passant++;
	// 	} if (pos->st->captured) {
	// 		captures++;
	// 	}
	// 	if (special == CASTLING) {
	// 		castles++;
	// 	}
	// 	if (special == PROMOTION) {
	// 		promotions++;
	// 	}
	// 	return 1ULL;
	// }
	if (depth == 0) {
		return 1;
	} else if (depth == 1) {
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

	for (U16 *move=&moves.moves[0]; move < &moves.moves[moves.count]; move++) {
		// only count special params on leaf nodes
		PositionMakeMove(pos, *move);
		nodes += helper<them>(pos, depth - 1);
		PositionUnmakeMove(pos);
	}
	return nodes;
}

template<Color turn>
U64 Perft(Position *pos, int depth, int output) {
	perft_captures = 0ULL;
	perft_en_passant = 0ULL;
	perft_castles = 0ULL;
	perft_promotions = 0ULL;
	perft_checks = 0ULL;
	perft_double_checks = 0ULL;
	perft_checkmates = 0ULL;
	perft_stalemates = 0ULL;

	U64 total = helper<turn>(pos, depth);

	if (output) {
		printf("Captures:			%lld\n", perft_captures);
		printf("Castles:			%lld\n", perft_castles);
		printf("Promotions:			%lld\n", perft_promotions);
		printf("En passant:			%lld\n", perft_en_passant);
		printf("Checks:				%lld\n", perft_checks);
		printf("Double checks:			%lld\n", perft_double_checks);
		printf("Checkmates:			%lld\n", perft_checkmates);
		printf("Stalemates:			%lld\n", perft_stalemates);
		printf("Total:					%lld\n\n", total);
	}
	return total;
}