#include "Evaluate.h"
#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include "Types.h"
#include "Magic.h"


// things that go into evaluation
// 1. material
// 2. pieces in center of board (besides rook)
// 3. pawns in center of board
// 4. pawns being close to promotion

// remember this is upside down!!!
static const U8 opening_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	1,2,2,2,2,2,2,1,
	1,2,2,2,2,2,2,1,
	1,2,3,7,7,3,2,1,
	1,2,3,7,7,3,2,1,
	3,3,3,4,4,3,3,3,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

static const U8 endgame_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	3,3,3,3,3,3,3,3,
	3,3,3,3,3,3,3,3,
	5,5,5,5,5,5,5,5,
	6,6,6,6,6,6,6,6,
	7,7,7,7,7,7,7,7,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

static U8 pawn_maps[3][2][64];
static U64 pawn_spans[2][64];
U64 passed_pawn_files[8];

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



static const int piece_values[PIECE_COUNT] = {
	0,
	1000,
	3000,
	3250,
	5000,
	9250,
	20000 // don't make this inf, this is just used for MVV LVA
};


static U8 chebyshev_dist[64][64];
static U8 in_attack_range[64][64];


int get_piece_value(PieceType pt) {
	return piece_values[pt];
}

static int get_chebyshev_dist(U16 sqr_1, U16 sqr_2) {
	return MAX(abs((sqr_1 % 8) - (sqr_2 % 8)), abs((sqr_1 / 8) - (sqr_2 / 8)));
}

static inline int is_near(U16 sqr, U16 king) {
	return chebyshev_dist[sqr][king] <= 3;
}

void EvalSystemInit() {
	for (int file=0; file<8; file++) {
		U64 bb = fileBB(file);
		if (file != 0) {
			bb |= (bb >> 1);
		} if (file != 7) {
			bb |= (bb << 1);
		}
		passed_pawn_files[file] = bb;
	}
	for (int sqr=a8; sqr<=h1; sqr++) {
		for (int sqr2=a8; sqr2<=h1; sqr2++) {
			chebyshev_dist[sqr][sqr2] = get_chebyshev_dist(sqr, sqr2);
			in_attack_range[sqr][sqr2] = is_near(sqr, sqr2);
		}
	}
	memcpy(&pawn_maps[OPENING][BLACK], opening_pawn_map, 64 * sizeof(U8));
	memcpy(&pawn_maps[MIDDLEGAME][BLACK], opening_pawn_map, 64 * sizeof(U8));
	memcpy(&pawn_maps[ENDGAME][BLACK], endgame_pawn_map, 64 * sizeof(U8));
	// flip
	for (int sqr=a8; sqr<=h1; sqr++) {
		pawn_maps[OPENING][WHITE][sqr] = pawn_maps[OPENING][BLACK][63 - (sqr)];
		pawn_maps[MIDDLEGAME][WHITE][sqr] = pawn_maps[MIDDLEGAME][BLACK][63 - (sqr)];
		pawn_maps[ENDGAME][WHITE][sqr] = pawn_maps[ENDGAME][BLACK][63 - (sqr)];

		pawn_spans[WHITE][sqr] = span_front_north(square_bb(sqr));
		pawn_spans[BLACK][sqr] = span_front_south(square_bb(sqr));
	}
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


static int gamestate;


static int piece_attackers[2];
static int piece_defenders[2];
static int pawn_attackers[2];
static int pawn_defenders[2];

static inline int CountEval(Position* position, Color turn) {
	int eval = 0;
	const U64 color_bb = position->colorBB[turn];
	const U64 enemy_bb = position->colorBB[!turn];
	const U64 pawns = position->pieceBB[PAWN] & color_bb;
	const U64 opposite_pawns = position->pieceBB[PAWN] & enemy_bb;

	const U16 king_sqr = position->king_squares[turn];
	const U16 enemy_king_sqr = position->king_squares[!turn];
	U64 king_control_squares = piece_attacks[KING][king_sqr];

	U64 pawns_iter = pawns;

	// This used to be in the pawn code but can be exactly added in a simple pass
	// by taking the squares the king controls, &ing it with the pawns, and
	// multiplying the pop count by some value

	// // give a bonus if the pawn is defended by the king in the endgame
	// if (gamestate == ENDGAME && get_bit(king_control_squares, square)) {
	// 	eval += 125;
	// }
	while (pawns_iter) {
		int square = pop_lsb(&pawns_iter);
		pawn_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		pawn_defenders[turn] += in_attack_range[king_sqr][square];
		// pawn map
		eval += ((int)pawn_maps[gamestate][turn][square]-2) * 175;

		// doubled pawns
		const U64 similar_pawns = pawn_spans[turn][square] & pawns;
		const U64 blocking_pawns = pawn_spans[turn][square] & opposite_pawns;
		eval -= pop_count(similar_pawns) * 175;
		// next up - give bonus for pawn chains
		// passed pawns

		if (blocking_pawns == 0) {
			if (gamestate == ENDGAME) {
				eval += 500;
				// // can pawn safely promote?
				// int safely_promote;
				// int promo_square = (turn == WHITE) ? (square % 8) : (square % 8) + 56;
				// int moves_for_enemy_king = chebyshev_dist[promo_square][position->king_squares[!turn]];
				// int dist = chebyshev_dist[promo_square][square];
				// safely_promote = MIN(5, dist) < moves_for_enemy_king - (position->turn==turn ? 0 : 1);

				// U64 enemy_piece_bb = enemy_bb ^ (position->pieceBB[KING] | position->pieceBB[PAWN]);
				// int enemy_piece_count = pop_count(enemy_piece_bb);
				
				// if (enemy_piece_count <= 3 && safely_promote) {
				// 	if (enemy_piece_count == 2) {
				// 		eval += 650;
				// 	} else if (enemy_piece_count == 1) {
				// 		eval += 1250;
				// 	} else {
				// 		eval += 5000;
				// 	}
				// } else {
				// 	eval += 550;
				// }
			} else if (gamestate == MIDDLEGAME) {
				eval += 225;
			} else {
				eval += 125;
			}
		}
		eval += 900;
	}
	return eval;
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
			return 150;
		} else if (surplus == 2) {
			return 1200;
		} else {
			return 2500;
		}
	}
	return 0;
}



inline int FlatEvaluate(Position *pos) {
	memset(pawn_attackers, 0, 2 * sizeof(int));
	memset(pawn_defenders, 0, 2 * sizeof(int));
	memset(piece_attackers, 0, 2 * sizeof(int));
	memset(piece_defenders, 0, 2 * sizeof(int));

	
	//pure materialistic evaluation
	
	int material[2] = {0};
	// for (int color = 0; color < 2; color++) {
	// 	U64 pieces = pos->colorBB[color];
	// 	while (pieces) {
	// 		int sqr = pop_lsb(&pieces);
	// 		PieceType pt = PositionGetPiece(pos, sqr);
	// 		switch (pt) {
	// 		case PAWN:
	// 			material[color] += 1000;
	// 			break;
	// 		case KNIGHT:
	// 			material[color] += 3000;
	// 			break;
	// 		case QUEEN:
	// 			material[color] += 9250;
	// 			break;
	// 		case ROOK:
	// 			material[color] += 5000;
	// 			break;
	// 		case BISHOP:
	// 			material[color] += 3000;
	// 			break;
	// 		}
	// 	}
	// }
	// if (pos->turn == WHITE) {
	// 	return material[0] - material[1];
	// } else {
	// 	return material[1] - material[0];
	// }

	int pieces_total = pop_count(pos->pieceBB[ANY] ^ (pos->pieceBB[KING] | pos->pieceBB[PAWN]));
	// determine phase of the game
	gamestate = OPENING;
	if (pieces_total <= 7) {
		gamestate = ENDGAME;
	} else if (pieces_total <= 10) {
		gamestate = MIDDLEGAME;
	}

	material[WHITE] = CountEval(pos, WHITE);
	material[BLACK] = CountEval(pos, BLACK);
	
	const U64 pieces_no_pawns[2] = {pos->colorBB[WHITE] ^ pos->pieceBB[PAWN], pos->colorBB[BLACK] ^ pos->pieceBB[PAWN]};
	const U64 pawns[2] = {pos->pieceBB[PAWN] & pos->colorBB[WHITE], pos->pieceBB[PAWN] & pos->colorBB[BLACK]};
	const U16 kings[2] = {pos->st->king_squares[WHITE], pos->st->king_squares[BLACK]};

	// U64 pawn_protected_squares[2] = {0ULL};
	// {
	// 	const U64 w_forward = pawns[WHITE] << 8;
	// 	const U64 b_forward = pawns[BLACK] >> 8;
	// 	pawn_protected_squares[WHITE] |= (w_forward & not_a_file) >> 1;
	// 	pawn_protected_squares[WHITE] |= (w_forward & not_h_file) << 1;
	// 	pawn_protected_squares[BLACK] |= (b_forward & not_a_file) >> 1;
	// 	pawn_protected_squares[BLACK] |= (b_forward & not_h_file) << 1;
	// }

	U64 rooks = pos->pieceBB[ROOK];
	while (rooks) {
		U16 square = pop_lsb(&rooks);
		Color color = PositionGetColor(pos, square);
		piece_attackers[color] += in_attack_range[kings[!color]][square];
		piece_defenders[color] += in_attack_range[kings[color]][square];
		// bonus for pieces it xrays
		U64 pseudo = piece_attacks[ROOK][square];
		material[color] += pop_count(pseudo & pieces_no_pawns[!color]) * 75;
		
		// bonus for squares it controls
		U64 att = attacks_bb(ROOK, square, pos->pieceBB[ANY]);
		material[color] += pop_count(att) * 25;
		U64 file = fileBB(square % 8);
		int opp_pawns_on_file = pop_count(file & pawns[!color]);
		int same_pawns_on_file = pop_count(file & pawns[color]);
		// bonus for open file
		if (opp_pawns_on_file == 0 && same_pawns_on_file == 0) {
			material[color] += 350;
		}
		// bonus for semi open file - not blocked by own pawns
		else if (opp_pawns_on_file != 0 && same_pawns_on_file == 0) {
			material[color] += 300;
		}
		// bonus for semi open file - blocked by own pawns
		else if (opp_pawns_on_file == 0 && same_pawns_on_file != 0) {
			material[color] += 150;
		}
		
		material[color] += 4500;
	}

	U64 bishops = pos->pieceBB[BISHOP];
	while (bishops) {
		U16 square = pop_lsb(&bishops);
		Color color = PositionGetColor(pos, square);
		piece_attackers[color] += in_attack_range[pos->st->king_squares[!color]][square];
		piece_defenders[color] += in_attack_range[pos->st->king_squares[color]][square];
		// squares it controls
		U64 att = attacks_bb(BISHOP, square, pos->pieceBB[ANY]);
		U64 pseudo = piece_attacks[BISHOP][square]; 
		// bonus for squares it controls
		material[color] += (pop_count(att) - 4) * 20;
		// bonus for pieces it attacks
		material[color] += (pop_count(att & pos->colorBB[!color])) * 35;
		// bonus for pieces it xrays
		material[color] += pop_count(pseudo & pieces_no_pawns[!color]) * 45;
		// bonus for if its protected
		int pawn_defenders = pop_count(pawns[color] & PawnControlBB[color][square]);
		material[color] += pawn_defenders * 100;
		material[color] += 3000;
	}

	U64 knights = pos->pieceBB[KNIGHT];
	while (knights) {
		U16 square = pop_lsb(&knights);
		Color color = PositionGetColor(pos, square);
		piece_attackers[color] += in_attack_range[kings[!color]][square];
		piece_defenders[color] += in_attack_range[kings[color]][square];
		// bonus for squares it controls
		U64 att = piece_attacks[KNIGHT][square];
		material[color] += centralized_knight_map[square] * 165;
		// bonus for pieces it attacks
		material[color] += pop_count(att & pos->colorBB[!color]) * 75;
		// bonus for if its protected
		int pawn_defenders = pop_count(pawns[color] & PawnControlBB[color][square]);
		material[color] += pawn_defenders * 175;
		material[color] += 2750;
	}

	U64 queens = pos->pieceBB[QUEEN];
	while (queens) {
		U16 square = pop_lsb(&queens);
		Color color = PositionGetColor(pos, square);
		piece_attackers[color] += in_attack_range[pos->st->king_squares[!color]][square];
		piece_defenders[color] += in_attack_range[pos->st->king_squares[color]][square];
		// squares it controls
		U64 att = attacks_bb(QUEEN, square, pos->pieceBB[ANY]);
		U64 pseudo = piece_attacks[QUEEN][square]; 
		// bonus for squares it controls
		material[color] += (pop_count(att) - 15) * 20;
		// bonus for pieces it attacks
		material[color] += (pop_count(att & pos->colorBB[!color])) * 50;
		// bonus for pieces it xrays
		material[color] += pop_count(pseudo & pieces_no_pawns[!color]) * 25;
		material[color] += 8000;
	}

	const U16 white_king = pos->king_squares[WHITE];
	const U16 black_king = pos->king_squares[BLACK];

	// Castling bonus for opening and middlegame
	if (gamestate == OPENING || gamestate == MIDDLEGAME) {
		// bonus for king being near edge of board
		// material[WHITE] += (abs((d3%8) - (white_king%8)) + abs((d3 / 8) - (white_king/8))) * 150;
		// material[BLACK] += (abs((d6%8) - (black_king%8)) + abs((d6 / 8) - (black_king/8))) * 150;
		// material[BLACK] += chebyshev_dist[d5][white_king] * 150;
		// squares exposed from
		if (pieces_total >= 9) {
			const U64 white_exposed = attacks_bb(QUEEN, white_king, pos->pieceBB[ANY]);
			const U64 black_exposed = attacks_bb(QUEEN, black_king, pos->pieceBB[ANY]);
			material[WHITE] -= pop_count(white_exposed) * 65;
			material[BLACK] -= pop_count(black_exposed) * 65;
		}
		if (pos->st->castled & BLACK_CASTLED) {
			// bonus for pieces in front of king
			// U64 black_piece_shield = 0ULL;
			// set_bit(black_piece_shield, black_king + 8);
			// if (black_king%8) {
			// 	set_bit(black_piece_shield, black_king + 7);
			// } if (black_king%8 != 7) {
			// 	set_bit(black_piece_shield, black_king + 9);
			// }
			// black_piece_shield &= pos->colorBB[BLACK];
			// material[BLACK] += pop_count(black_piece_shield) * 125;
			material[BLACK] += 650;
		} else {
			if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) == 0) {
				material[BLACK] -= 250;
			} if ((pos->st->castling_rights ^ BLACK_CASTLE_QUEENSIDE) == 0) {
				material[BLACK] -= 250;
			}
		}

		if (pos->st->castled & WHITE_CASTLED) {
			// pieces in front of king
			// U64 white_piece_shield = 0ULL;
			// set_bit(white_piece_shield, white_king - 8);
			// if (white_king%8) {
			// 	set_bit(white_piece_shield, white_king - 9);
			// } if (white_king%8 != 7) {
			// 	set_bit(white_piece_shield, white_king - 7);
			// }
			// white_piece_shield &= pos->colorBB[WHITE];
			// material[WHITE] += pop_count(white_piece_shield) * 125;
			material[WHITE] += 650;
		} else {
			if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) == 0){
				material[WHITE] -= 250;
			} if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) == 0) {
				material[WHITE] -= 250;
			}
		}
	}
	
	if (gamestate == ENDGAME) {
		// usher king to edge of board in endgame
		if (material[WHITE] - material[BLACK] > 6000) {
			material[WHITE] += DistanceToCenter(black_king) * 800;
		} else if (material[BLACK] - material[WHITE] > 6000) {
			material[BLACK] += DistanceToCenter(white_king) * 800;
		} else {
			// if position is in balance how active are the kings?
		 	material[WHITE] += (4 - DistanceToCenter(white_king)) * 1000;
		 	material[BLACK] += (4 - DistanceToCenter(black_king)) * 1000;
		}
		// U64 white_pawns = pos->pieceBB[PAWN] & pos->colorBB[WHITE];
		// while (white_pawns) {
		// 	int sqr = pop_lsb(&white_pawns);
		// 	whiteMaterial += num_squares_to_edge[sqr][0] * 600;
		// }
		// U64 black_pawns = pos->pieceBB[PAWN] & pos->colorBB[BLACK];
		// while (black_pawns) {
		// 	int sqr = pop_lsb(&black_pawns);
		// 	blackMaterial += num_squares_to_edge[sqr][1] * 600;
		// }
	}
	int white_attack_surplus = piece_attackers[WHITE] - piece_defenders[BLACK];
	int black_attack_surplus = piece_attackers[BLACK] - piece_defenders[WHITE];
	material[WHITE] += get_attack_surplus_bonus(white_attack_surplus);
	material[BLACK] += get_attack_surplus_bonus(black_attack_surplus);
	
	// calculate king safety
	// U64 white_pieces = pos->colorBB[WHITE] ^ (pos->pieceBB[KING]);
	// U64 black_pieces = pos->colorBB[BLACK] ^ (pos->pieceBB[KING]);
	// int white_pieces_near_black_king=0;
	// int white_pieces_near_white_king=0;
	// int black_pieces_near_white_king=0;
	// int black_pieces_near_black_king=0;

	// int white_material_attacking=0;
	// int white_material_defending=0;
	// int black_material_attacking=0;
	// int black_material_defending=0;
	// while (white_pieces) {
	// 	U16 sqr = pop_lsb(&white_pieces);
	// 	int attack_dist = chebyshev_dist[sqr][black_king];
	// 	int defend_dist = chebyshev_dist[sqr][white_king];
	// 	PieceType pt = PositionGetPiece(pos, sqr);
	// 	int mat = piece_values[pt];
	// 	if (attack_dist <= 3) {
	// 		white_material_attacking += mat;
	// 		if (pt == PAWN) {
	// 			whiteMaterial += 250;
	// 		} else {
	// 			white_pieces_near_black_king++;
	// 		}
	// 	} if (defend_dist <= 3) {
	// 		white_material_defending += mat;
	// 		white_pieces_near_white_king++;
	// 	}
	// }
	// while (black_pieces) {
	// 	U16 sqr = pop_lsb(&black_pieces);
	// 	int attack_dist = chebyshev_dist[sqr][white_king];
	// 	int defend_dist = chebyshev_dist[sqr][black_king];
	// 	PieceType pt = PositionGetPiece(pos, sqr);
	// 	int mat = piece_values[pt];
	// 	if (attack_dist <= 3) {
	// 		black_material_attacking += mat;
	// 		if (pt == PAWN) {
	// 			blackMaterial += 250;
	// 		} else {
	// 			black_pieces_near_white_king++;
	// 		}
	// 	} if (defend_dist <= 3) {
	// 		black_material_defending += mat;
	// 		black_pieces_near_black_king++;
	// 	}
	// }
	// int white_diff = (white_material_attacking - black_material_defending);
	// int black_diff = (black_material_attacking - white_material_defending);
	// if (white_diff > 0) {
	// 	whiteMaterial += white_diff*0.5;
	// }
	// if (black_diff > 0) {
	// 	blackMaterial += black_diff*0.5;
	// }
	// int white_attack_surplus = white_pieces_near_black_king - black_pieces_near_black_king;
	// int black_attack_surplus = black_pieces_near_white_king - white_pieces_near_white_king;
	// whiteMaterial += get_attack_surplus_bonus(white_attack_surplus);
	// blackMaterial += get_attack_surplus_bonus(black_attack_surplus);

	// Defenders and attackers near king
	if (pos->turn == WHITE) {
		return material[WHITE] - material[BLACK];
	}
	else {
		return material[BLACK] - material[WHITE];
	}
}