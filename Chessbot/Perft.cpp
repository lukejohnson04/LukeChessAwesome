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
static U64 helper(Position* pos, int depth, const int track_specials) {
	constexpr Color them = !turn;

	U64 nodes = 0ULL;
	Moves moves;
	// if (pos->turn == WHITE) {
		// moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,turn>(pos);
	// } else {
	    //	moves = PositionGenerateMoves<MOVE_TYPE_NORMAL,turn>(pos);
	// }
	if (track_specials) {
		moves = PositionGenerateLegalMoves<turn>(pos);
		if (depth == 0) {
			if (moves.count == 0) {
				if (pos->st->checkers) {
					perft_checkmates++;
				} else {
					perft_stalemates++;
				}
			}
			if (pos->st->checkers) {
				perft_checks++;
				if (more_than_one(pos->st->checkers)) {
					perft_double_checks++;
				}
			}
			U16 special = get_special_type(pos->st->last_move);
			if (special == EN_PASSANT) {
				perft_en_passant++;
			} if (pos->st->captured) {
				perft_captures++;
			}
			if (special == CASTLING) {
				perft_castles++;
			}
			if (special == PROMOTION) {
				perft_promotions++;
			}
			return 1ULL;
		}
	} else {
		if (depth == 0) {
			return 1;
		} else if (depth == 1) {
			moves = PositionGenerateLegalMoves<turn>(pos);
			return moves.count;
		}
	}
	moves = PositionGenerateLegalMoves<turn>(pos);

	for (U16 *move=&moves.moves[0]; move < &moves.moves[moves.count]; move++) {
		// only count special params on leaf nodes
		PositionMakeMove(pos, *move);
		nodes += helper<them>(pos, depth - 1, track_specials);
		PositionUnmakeMove(pos);
	}
	return nodes;
}

template<Color turn>
inline U64 Perft(Position *pos, int depth, int track_specials) {
	perft_captures = 0ULL;
	perft_en_passant = 0ULL;
	perft_castles = 0ULL;
	perft_promotions = 0ULL;
	perft_checks = 0ULL;
	perft_double_checks = 0ULL;
	perft_checkmates = 0ULL;
	perft_stalemates = 0ULL;

	U64 total = helper<turn>(pos, depth, track_specials);

	if (track_specials) {
		printf("Captures:			%lu\n", perft_captures);
		printf("Castles:			%lu\n", perft_castles);
		printf("Promotions:			%lu\n", perft_promotions);
		printf("En passant:			%lu\n", perft_en_passant);
		printf("Checks:				%lu\n", perft_checks);
		printf("Double checks:			%lu\n", perft_double_checks);
		printf("Checkmates:			%lu\n", perft_checkmates);
		printf("Stalemates:			%lu\n", perft_stalemates);
		printf("Total:					%lu\n\n", total);
	}
	return total;
}