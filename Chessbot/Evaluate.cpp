#include "Evaluate.h"

int evaluated_positions=0;

// things that go into evaluation
// 1. material
// 2. pieces in center of board (besides rook)
// 3. pawns in center of board
// 4. pawns being close to promotion

// remember this is upside down!!!
static int opening_pawn_map[2][64] = {
	{
		0,0,0,0,0,0,0,0,
		1,2,2,2,2,2,2,1,
		1,2,2,2,2,2,2,1,
		1,2,4,8,8,4,2,1,
		1,2,4,7,7,4,2,1,
		3,3,3,4,4,3,3,3,
		9,9,9,9,9,9,9,9,
		9,9,9,9,9,9,9,9
	}, 	{
		0,0,0,0,0,0,0,0,
		1,2,2,2,2,2,2,1,
		1,2,2,2,2,2,2,1,
		1,2,4,8,8,4,2,1,
		1,2,4,7,7,4,2,1,
		3,3,3,4,4,3,3,3,
		9,9,9,9,9,9,9,9,
		9,9,9,9,9,9,9,9
	}
};

static int endgame_pawn_map[2][64] = {
	{
		9,9,9,9,9,9,9,9,
		9,9,9,9,9,9,9,9,
		7,7,7,7,7,7,7,7,
		6,6,6,6,6,6,6,6,
		5,5,5,5,5,5,5,5,
		3,3,3,3,3,3,3,3,
		3,3,3,3,3,3,3,3,
		0,0,0,0,0,0,0,0
	},

	{
		0,0,0,0,0,0,0,0,
		3,3,3,3,3,3,3,3,
		3,3,3,3,3,3,3,3,
		5,5,5,5,5,5,5,5,
		6,6,6,6,6,6,6,6,
		7,7,7,7,7,7,7,7,
		9,9,9,9,9,9,9,9,
		9,9,9,9,9,9,9,9
	}
};

// for each gamestate and color
static U64 pawn_spans[64][2];
U64 passed_pawn_squares[2][64];

static U8 bishop_control_map[64];

static const U8 centralized_knight_map[] = {
	0,2,2,2,2,2,2,0,
	2,4,4,4,4,4,4,2,
	2,4,6,6,6,6,4,2,
	2,4,6,8,8,6,4,2,
	2,4,6,8,8,6,4,2,
	2,4,6,6,6,6,4,2,
	2,4,4,4,4,4,4,2,
	0,2,2,2,2,2,2,0
};

/*
static const U8 test_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	1,1,1,1,1,1,1,1,
	2,3,3,3,3,3,3,2,
	2,3,4,8,8,4,3,2,
	2,3,4,8,8,4,3,2,
	2,3,3,3,3,3,3,2,
	1,1,1,1,1,1,1,1,
	0,0,0,0,0,0,0,0
};
*/
// flip indices - so we don't have to recalculate things
static int flip[2][64] = { {
	56, 57, 58, 59, 60, 61, 62, 63,
	48, 49, 50, 51, 52, 53, 54, 55,
	40, 41, 42, 43, 44, 45, 46, 47,
	32, 33, 34, 35, 36, 37, 38, 39,
	24, 25, 26, 27, 28, 29, 30, 31,
	16, 17, 18, 19, 20, 21, 22, 23,
	8, 9, 10, 11, 12, 13, 14, 15,
	0, 1, 2, 3, 4, 5, 6, 7
	},
	{0}
};


static const int piece_values[PIECE_COUNT] = {
	0,
	100,
	300,
	300,
	500,
	925,
	4000 // don't make this inf, this is just used for MVV LVA
};


static U64 pawn_shield_squares[4];
static U64 castle_regions[4];

static int chebyshev_dist[64][64];
static bool in_attack_range[64][64];


inline int get_piece_value(PieceType pt) {
	return piece_values[pt];
}

static int get_chebyshev_dist(Square sqr_1, Square sqr_2) {
	return MAX(abs((sqr_1 % 8) - (sqr_2 % 8)), abs((sqr_1 / 8) - (sqr_2 / 8)));
}

static inline int is_near(Square sqr, Square king) {
	return chebyshev_dist[sqr][king] <= 4;
}

static inline U64 backwards_pawns_white(U64 pawns_w, U64 pawns_b) {
	U64 white_stops = pawns_w >> 8;
	
	U64 white_attack_spans = 0ULL;
	white_attack_spans |= (pawns_w & not_a_file) >> 1;
	white_attack_spans |= (pawns_w & not_h_file) << 1;
	white_attack_spans = span_front_north(white_attack_spans);
	
	U64 black_attack_spans = 0ULL;
	black_attack_spans |= (pawns_b & not_a_file) >> 1;
	black_attack_spans |= (pawns_b & not_h_file) << 1;
	black_attack_spans = span_front_south(black_attack_spans);

	return (white_stops & black_attack_spans & ~white_attack_spans) << 8;
}

static inline U64 backwards_pawns_black(U64 pawns_b, U64 pawns_w) {
	U64 black_stops = pawns_b << 8;
	
	U64 black_attack_spans = 0ULL;
	black_attack_spans |= (pawns_b & not_a_file) >> 1;
	black_attack_spans |= (pawns_b & not_h_file) << 1;
	black_attack_spans = span_front_south(black_attack_spans);
	
	U64 white_attack_spans = 0ULL;
	white_attack_spans |= (pawns_w & not_a_file) >> 1;
	white_attack_spans |= (pawns_w & not_h_file) << 1;
	white_attack_spans = span_front_north(black_attack_spans);

	return (black_stops & white_attack_spans & ~black_attack_spans) >> 8;
}


void EvalSystemInit() {
	const int opening_pawn_bonus = 4;
	const int endgame_pawn_bonus = 8;

	for (Square sqr=0; sqr<64; sqr++) {
		flip[BLACK][sqr] = sqr;
	}

	for (Square sqr=a8; sqr<=h1; sqr++) {
		for (Square sqr2=a8; sqr2<=h1; sqr2++) {
			chebyshev_dist[sqr][sqr2] = get_chebyshev_dist(sqr, sqr2);
			in_attack_range[sqr][sqr2] = is_near(sqr, sqr2);
		}
		opening_pawn_map[BLACK][sqr] = (opening_pawn_map[BLACK][sqr]-2) * opening_pawn_bonus;
		endgame_pawn_map[BLACK][sqr] = endgame_pawn_map[BLACK][sqr] * endgame_pawn_bonus;

		pawn_spans[sqr][WHITE] = span_front_north(square_bb(sqr));
		pawn_spans[sqr][BLACK] = span_front_south(square_bb(sqr));
		passed_pawn_squares[WHITE][sqr] = pawn_spans[sqr][WHITE];
		passed_pawn_squares[BLACK][sqr] = pawn_spans[sqr][BLACK];
		if (sqr % 8 != 0) {
			passed_pawn_squares[WHITE][sqr] |= pawn_spans[sqr][WHITE] >> 1;
			passed_pawn_squares[BLACK][sqr] |= pawn_spans[sqr][BLACK] >> 1;
		} if (sqr % 8 != 7) {
			passed_pawn_squares[WHITE][sqr] |= pawn_spans[sqr][WHITE] << 1;
			passed_pawn_squares[BLACK][sqr] |= pawn_spans[sqr][BLACK] << 1;
		}
		bishop_control_map[sqr] = (U8)pop_count(piece_attacks[BISHOP][sqr]);
	}
	for (int sqr=a8; sqr<=h1; sqr++) {
		opening_pawn_map[WHITE][sqr] = opening_pawn_map[BLACK][flip[WHITE][sqr]];
		endgame_pawn_map[WHITE][sqr] = endgame_pawn_map[BLACK][flip[WHITE][sqr]];
	}
	// for (int sqr=a8; sqr)
	// kingside first
	U64 kingside_b = 0ULL;
	set_bit(kingside_b, f7);
	set_bit(kingside_b, g7);
	set_bit(kingside_b, h7);
	set_bit(kingside_b, g6);
	set_bit(kingside_b, h6);
	pawn_shield_squares[0] = kingside_b;
	U64 queenside_b = 0ULL;
	set_bit(queenside_b, a7);
	set_bit(queenside_b, b7);
	set_bit(queenside_b, c7);
	set_bit(queenside_b, d7);
	set_bit(queenside_b, a6);
	pawn_shield_squares[1] = queenside_b;
	pawn_shield_squares[2] = flipVertical(pawn_shield_squares[0]);
	pawn_shield_squares[3] = flipVertical(pawn_shield_squares[1]);

	U64 kingside_b_region = 0ULL;
	set_bit(kingside_b_region, f8);
	set_bit(kingside_b_region, g8);
	set_bit(kingside_b_region, h8);
	set_bit(kingside_b_region, g7);
	set_bit(kingside_b_region, h7);
	castle_regions[0] = kingside_b_region;
	U64 queenside_b_region = 0ULL;
	set_bit(queenside_b_region, a8);
	set_bit(queenside_b_region, b8);
	set_bit(queenside_b_region, c8);
	set_bit(queenside_b_region, d8);
	set_bit(queenside_b_region, a7);
	castle_regions[1] = queenside_b_region;

	castle_regions[2] = flipVertical(castle_regions[0]);
	castle_regions[3] = flipVertical(castle_regions[1]);
	// flip
	// for (int sqr=a8; sqr<=h1; sqr++) {
	// 	pawn_maps[OPENING][WHITE][sqr] = pawn_maps[OPENING][BLACK][63 - (sqr)];
	// 	pawn_maps[MIDDLEGAME][WHITE][sqr] = pawn_maps[MIDDLEGAME][BLACK][63 - (sqr)];
	// 	pawn_maps[ENDGAME][WHITE][sqr] = pawn_maps[ENDGAME][BLACK][63 - (sqr)];

	// }
	// DebugOutputBB(pawn_maps[ENDGAME][WHITE]);
	// printf("\n");
	// for (int sqr=a8; sqr<=h1; sqr++) {
	// 	printf("%d", pawn_maps[ENDGAME][BLACK][sqr]);
	// 	if (sqr%8==7) {
	// 		printf("\n");
	// 	}
	// }
	// printf("\n");
}



int GetGamestate(Position *pos) {
	int pieces_total = pop_count(pos->pieceBB[ANY] ^ (pos->pieceBB[KING] | pos->pieceBB[PAWN]));
	// determine phase of the game
	int res = OPENING;
	if (pieces_total <= 7) {
		res = ENDGAME;
	} else if (pieces_total <= 10) {
		res = MIDDLEGAME;
	}
	return res;
}

static inline int DistanceToCenter(U16 king_pos) {
	int KingFile = king_pos % 8;
	int KingRank = king_pos / 8;
	int KingDistToCenterFile = MAX(3 - KingFile, KingFile - 4);
	int KingDistToCenterRank = MAX(3 - KingRank, KingRank - 4);
	int KingDistToCenter = KingDistToCenterFile + KingDistToCenterRank;
	return KingDistToCenter;
}


static inline int get_attack_surplus_bonus(int surplus) {
	if (surplus > 0) {
		if (surplus == 1) {
			return 15;
		} else if (surplus == 2) {
			return 75;
		} else {
			return 115;
		}
	}
	return 0;
}


// These should likely be interpolated later
static const int passed_bonus[3] = {
	25,		// Opening
	45,		// Middlegame
	75		// Endgame
};



inline int FlatEvaluate(Position *pos) {
	int piece_attackers[2] = {0};
	int piece_defenders[2] = {0};
	int material[2] = {0};

	//pure materialistic evaluation
	
	// for (int color = 0; color < 2; color++) {
	// 	U64 pieces = pos->colorBB[color];
	// 	U64 pawns = pos->pieceBB[PAWN] & pieces;
	// 	while (pieces) {
	// 		U16 sqr = pop_lsb(&pieces);
	// 		PieceType pt = PositionGetPiece(pos, sqr);
	// 		material[color] += get_piece_value(pt);
	// 	}
	// 	while (pawns) {
	// 		U16 sqr = pop_lsb(&pawns);
	// 		material[color] += opening_pawn_map[color][sqr];
	// 	}
	// }
	// if (pos->turn == WHITE) {
	// 	return material[0] - material[1];
	// } else {
	// 	return material[1] - material[0];
	// }

	// FIX SEARCH EXPLOSION!!
	int pieces_total = pop_count(pos->pieceBB[ANY] ^ (pos->pieceBB[KING] | pos->pieceBB[PAWN]));
	// determine phase of the game
	const int gamestate = pieces_total <= 7 ? ENDGAME : pieces_total <= 10 ? MIDDLEGAME : OPENING;
	// loop over all pieces
	const U64 pawns[2] = {pos->pieceBB[PAWN] & pos->colorBB[WHITE], pos->pieceBB[PAWN] & pos->colorBB[BLACK]};

	U64 pawn_control[2];
	{
		const U64 forward_w = (pawns[WHITE]) >> 8;
		const U64 forward_b = (pawns[BLACK]) << 8;
		pawn_control[WHITE] = (forward_w & not_a_file) >> 1 |  (forward_w & not_h_file) << 1;
		pawn_control[BLACK] = (forward_b & not_a_file) >> 1 |  (forward_b & not_h_file) << 1;
	}
	const U64 *control = pos->st->control;
	const int minor_piece_unprotected_penalty = 5;


	// check if pawn hash table entry exists
	TTP_Entry *pawn_tt_entry = TTP_GetEntry(pos->st->hash_pawns);
	if (pawn_tt_entry) {
		material[WHITE] += pawn_tt_entry->eval;
	} else {
		int pawn_eval[2]={0};
		// backwards pawns
		const int backwards_penalty = 8;
		const U64 wBackwards = backwards_pawns_white(pawns[WHITE], pawns[BLACK]);
		const U64 bBackwards = backwards_pawns_black(pawns[BLACK], pawns[WHITE]);
		pawn_eval[WHITE] -= pop_count(wBackwards) * backwards_penalty;
		pawn_eval[BLACK] -= pop_count(bBackwards) * backwards_penalty;

		const int doubled_penalty=11;
		const int protected_bonus_pawn = 4;
		// now evaluate them individually
		U64 pawn_iter = pos->pieceBB[PAWN];
		while (pawn_iter) {
			Square sqr = pop_lsb(pawn_iter);
			Color color = PositionGetColor(pos, sqr);

			// greater bonus the fewer pieces there are on the board
			pawn_eval[color] += opening_pawn_map[color][sqr];
			// doubled pawns
			const U64 similar_pawns = pawn_spans[sqr][color] & pawns[color];
			pawn_eval[color] -= pop_count(similar_pawns) * doubled_penalty;
			// pawn chain
			const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
			pawn_eval[color] += pop_count(protectors) * protected_bonus_pawn;
			pawn_eval[color] += 95;
		}
		// store in tt
		TTP_SetEntry(pos->st->hash_pawns, pawn_eval[WHITE]-pawn_eval[BLACK]);
		material[WHITE] += pawn_eval[WHITE];
		material[BLACK] += pawn_eval[BLACK];
	}
	// passed pawns
	U64 pawn_iter = pos->pieceBB[PAWN];
	while (pawn_iter) {
		Square sqr = pop_lsb(pawn_iter);
		Color color = PositionGetColor(pos, sqr);
		if ((passed_pawn_squares[color][sqr] & pos->pieceBB[PAWN]) == 0) {
			int bonus;
			bonus = passed_bonus[gamestate];
			bonus += endgame_pawn_map[color][sqr];
			material[color] += bonus;
		}
	}

	for (PieceType pt = KNIGHT; pt<=QUEEN; pt++) {
		U64 pieces = pos->pieceBB[pt];
		while (pieces) {
			Square sqr = pop_lsb(pieces);
			Color color = PositionGetColor(pos, sqr);

			piece_attackers[color] += in_attack_range[pos->st->king_squares[!color]][sqr];
			piece_defenders[color] += in_attack_range[pos->st->king_squares[color]][sqr];
  
			// can this be fully precomputed somehow?
			const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
			int piece_eval=get_piece_value(pt);
			U64 pseudo;
			U64 attacks;
			switch(pt) {
			case KNIGHT:
			{
				piece_eval += (centralized_knight_map[sqr]-2) * 4;
				// // bonus if protected by pawns
				const int protected_bonus_knight = 8;
				piece_eval += pop_count(protectors) * protected_bonus_knight;
				// // // bonus for pieces it attacks
				const int attack_bonus = 6;
				attacks = piece_attacks[KNIGHT][sqr];
				piece_eval += pop_count(attacks & pos->colorBB[!color]) * attack_bonus;
				// penalty for unprotected
				// this code just dont work lol control isnt in sync
				// outpost bonus
			}
				break;
			case BISHOP:
			{
				pseudo = piece_attacks[BISHOP][sqr];
				// bonus for pieces it controls
				// make this faster
				// {
				attacks = attacks_bb(BISHOP, sqr, pos->pieceBB[ANY]);
				piece_eval += (pop_count(attacks) - 4) * 5;
				// }
				// bonus for pieces it xrays
				piece_eval += pop_count(pseudo & pos->colorBB[!color]) * 3;
				// bonus if protected by pawn
				// make this faster
				// {
				const int protected_bonus_bishop = 7;
				piece_eval += pop_count(protectors) * protected_bonus_bishop;
				// }
				// penalty for unprotected
				break;
			}
			case ROOK:
			{
				// bonus for semi open file
				const U64 blocking_pawns = pawn_spans[sqr][color] & pos->pieceBB[PAWN];
				if (blocking_pawns == 0) {
					piece_eval += 25;
				} else if (!more_than_one(blocking_pawns)) {
					if (blocking_pawns & pawns[color]) {
						piece_eval += 12;
					} else {
						piece_eval += 20;
					}
				}
				// bonus for pieces it x rays
				pseudo = piece_attacks[ROOK][sqr];
				piece_eval += pop_count(pseudo & pos->colorBB[!color]) * 7;
				// bonus for pieces it attacks
				attacks = attacks_bb(ROOK, sqr, pos->pieceBB[ANY]);
				const int rook_attack_bonus = 10;
				piece_eval += pop_count(attacks & pos->colorBB[!color]) * rook_attack_bonus;
				// rook on 7th
				const int rook_on_7th_bonus = 23;
				if (square_bb(sqr) & (color == WHITE ? Rank7BB : Rank2BB)) {
					piece_eval += rook_on_7th_bonus;
				}
			}
				break;
			case QUEEN:
				break;
			default:
				break;
			}
			material[color] += piece_eval;
		}
	}

	// knight outposts
	const int outpost_bonus = 11;
	U64 outposts[2];
	outposts[WHITE] = (pawn_control[WHITE] & black_half) & ~pawn_control[BLACK];
	outposts[BLACK] = (pawn_control[BLACK] & white_half) & ~pawn_control[WHITE];
	material[WHITE] += pop_count(outposts[WHITE] & pos->pieceBB[KNIGHT] & pos->colorBB[WHITE]) * outpost_bonus;
	material[BLACK] += pop_count(outposts[BLACK] & pos->pieceBB[KNIGHT] & pos->colorBB[BLACK]) * outpost_bonus;

	// minor piece undefended penalty
	material[WHITE] -= (pop_count(control[WHITE] & ((pos->pieceBB[KNIGHT] | pos->pieceBB[BISHOP]) & pos->colorBB[WHITE]))) * minor_piece_unprotected_penalty;
	material[BLACK] -= (pop_count(control[BLACK] & ((pos->pieceBB[KNIGHT] | pos->pieceBB[BISHOP]) & pos->colorBB[BLACK]))) * minor_piece_unprotected_penalty;


	U64 open_files = 0ULL;
	U64 semi_open_files = 0ULL;
	for (int file=0; file<8; file++) {
		const U64 pawns_on_file = fileBB(file) & pos->pieceBB[PAWN];
		// NOTE this doesnt account for doubled enemy pawns and no protectors in front of king lol
		if (pawns_on_file == 0) {
			open_files |= fileBB(file);
		} else if (!more_than_one(pawns_on_file)) {
			semi_open_files |= fileBB(file);
		}
	}

	int safety_penalty[2] = {0};
	// // king safety
	if (gamestate == OPENING || gamestate == MIDDLEGAME) {
		if (pos->st->castled & BLACK_CASTLED) {
			material[BLACK] += 38;
		} else {
			if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) == 0) {
				material[BLACK] -= 15;
			} if ((pos->st->castling_rights ^ BLACK_CASTLE_QUEENSIDE) == 0) {
				material[BLACK] -= 15;
			}
		}

		if (pos->st->castled & WHITE_CASTLED) {
			material[WHITE] += 38;
		} else {
			if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) == 0){
				material[WHITE] -= 15;
			} if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) == 0) {
				material[WHITE] -= 15;
			}
		}
		const int king_semiopen_penalty = 15;
		const int king_open_penalty = 23;
		const int king_semiopen_near_penalty = 11;
		const int king_open_near_penalty = 14;

		for (int color=WHITE; color<=BLACK; color++) {
			// king on semi open or open file, or semi open or open file next to king
			if (square_bb(pos->st->king_squares[color]) & open_files) {
				safety_penalty[color] += king_open_penalty;
			} else if (square_bb(pos->st->king_squares[color]) & semi_open_files) {
				safety_penalty[color] += king_semiopen_penalty;
			}
			// squares next to king
			if (pos->st->king_squares[color]%8 != 0) {
				Square left_sqr = pos->st->king_squares[color]-1;
				if (get_bit(open_files, left_sqr)) {
					safety_penalty[color] += king_open_near_penalty;
				} else if (get_bit(semi_open_files, left_sqr)) {
					safety_penalty[color] += king_semiopen_near_penalty;
				}
			} if (pos->st->king_squares[color]%8 != 7) {
				Square right_sqr = pos->st->king_squares[color]+1;
				if (get_bit(open_files, right_sqr)) {
					safety_penalty[color] += king_open_near_penalty;
				} else if (get_bit(semi_open_files, right_sqr)) {
					safety_penalty[color] += king_semiopen_near_penalty;
				}
			}
		}
	 	// // pawn shield
		const int pawn_shield_penalty = 32;
		U64 king_bb_w = square_bb(pos->st->king_squares[WHITE]);
		U64 king_bb_b = square_bb(pos->st->king_squares[BLACK]);
		if (castle_regions[0] & king_bb_b) {
			// kingside pawns in front of black
			material[BLACK] -= (3 - pop_count(pawns[BLACK] & pawn_shield_squares[0])) * pawn_shield_penalty;
		} else if (castle_regions[1] & king_bb_b) {
			// queenside pawns in front of black
			material[BLACK] -= (3 - pop_count(pawns[BLACK] & pawn_shield_squares[1])) * pawn_shield_penalty;
		}
		if (castle_regions[2] & king_bb_w) {
			// kingside pawns in front of white
			material[WHITE] -= (3 - pop_count(pawns[WHITE] & pawn_shield_squares[2])) * pawn_shield_penalty;
		} else if (castle_regions[3] & king_bb_w) {
			// queenside pawns in front of white
			material[WHITE] -= (3 - pop_count(pawns[WHITE] & pawn_shield_squares[3])) * pawn_shield_penalty;
		}
	}


	if (gamestate == ENDGAME) {
		// active king in endgame
		const int active_king_endgame_bonus = 7;
		material[WHITE] += centralized_knight_map[pos->st->king_squares[WHITE]] * active_king_endgame_bonus;
		material[BLACK] += centralized_knight_map[pos->st->king_squares[BLACK]] * active_king_endgame_bonus;
		// king attacking pawns
		// ought to refactor this to just general "is piece protected?" bonus
		const int king_attacking_pawns_bonus = 16;
		const U64 king_attacks_white = piece_attacks[KING][pos->st->king_squares[WHITE]];
		const U64 king_attacks_black = piece_attacks[KING][pos->st->king_squares[BLACK]];
		material[WHITE] += pop_count(king_attacks_white & pawns[BLACK]) * king_attacking_pawns_bonus;
		material[BLACK] += pop_count(king_attacks_black & pawns[WHITE]) * king_attacking_pawns_bonus;
		// king defending pawns
		const int king_defending_pawns_bonus = 9;
		material[WHITE] += pop_count(king_attacks_white & pawns[WHITE]) * king_defending_pawns_bonus;
		material[BLACK] += pop_count(king_attacks_black & pawns[BLACK]) * king_defending_pawns_bonus;
	}

	int white_attack_surplus = MIN(0,piece_attackers[WHITE] - piece_defenders[BLACK]);
	int black_attack_surplus = MIN(0,piece_attackers[BLACK] - piece_defenders[WHITE]);

	safety_penalty[WHITE] *= (1 + black_attack_surplus);
	safety_penalty[BLACK] *= (1 + white_attack_surplus);

	if (pos->piece_count[QUEEN + BLACK * 7] == 0) {
		safety_penalty[WHITE] /= 2;
	}
	if (pos->piece_count[QUEEN + WHITE * 7] == 0) {
		safety_penalty[BLACK] /= 2;
	}
	
	material[WHITE] += get_attack_surplus_bonus(white_attack_surplus);
	material[BLACK] += get_attack_surplus_bonus(black_attack_surplus);

	material[WHITE] -= safety_penalty[WHITE];
	material[BLACK] -= safety_penalty[BLACK];

	evaluated_positions++;
	// Defenders and attackers near king
	return material[pos->turn] - material[!pos->turn];
}

int StaticExchangeEvaluation(Position *pos, U16 move, Color turn) {
	const Square sqr = to_sqr(move);
	Square attacker_pos = from_sqr(move);
	// immediate attackers
	U64 xRayUpdate = pos->pieceBB[PAWN] | pos->pieceBB[BISHOP] | pos->pieceBB[ROOK] | pos->pieceBB[QUEEN];
	
	U64 occupancy = pos->pieceBB[ANY];
	U64 attackers[2];
	U64 color_bb[2] = {pos->colorBB[WHITE], pos->colorBB[BLACK]};

	attackers[WHITE] = see_attackers_to(pos, sqr, occupancy, WHITE, color_bb[WHITE]);
	attackers[BLACK] = see_attackers_to(pos, sqr, occupancy, BLACK, color_bb[BLACK]);

	int scores[32];
	int scores_index=0;
	scores[0] = get_piece_value(PositionGetPiece(pos, sqr));
	// undefended
	PieceType pt = PositionGetPiece(pos, from_sqr(move));
	//attackers[!turn] = attackers_to_col(&pos, sqr, occupancy, !turn);
	// This is the piece currently on the square
	do {
		scores_index++;
		scores[scores_index] = get_piece_value(pt) - scores[scores_index-1];
		if (MAX(-scores[scores_index-1], scores[scores_index]) < 0) {
			break;
		}
		pop_bit(occupancy, attacker_pos);
		pop_bit(color_bb[turn], attacker_pos);
		pop_bit(attackers[turn], attacker_pos);

		// if there could be x ray pieces behind it, update everything
		if (get_bit(xRayUpdate, attacker_pos)) {
			attackers[WHITE] = see_attackers_to(pos, sqr, occupancy, WHITE, color_bb[WHITE]);
			attackers[BLACK] = see_attackers_to(pos, sqr, occupancy, BLACK, color_bb[BLACK]);
		}
		turn = !turn;
		attacker_pos = GetLeastValuablePiece(pos, attackers[turn], &pt);
	} while (attacker_pos != SQUARE_NONE);
	while (--scores_index) {
		scores[scores_index-1] = -MAX(-scores[scores_index-1], scores[scores_index]);
	}
	// heres how it works:
	// iterative over every attacker of the piece. take with lowest value piece.
	// switch sides. continue.
	// when there are no attackers left, we have our final value
	// there can't be x ray pieces behind knight or king
	return scores[0];
}