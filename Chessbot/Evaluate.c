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
static const char opening_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	1,2,2,2,2,2,2,1,
	1,2,2,3,3,2,2,1,
	1,2,3,7,7,3,2,1,
	1,2,3,6,6,3,2,1,
	3,3,3,4,4,3,3,3,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

static const char endgame_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	3,3,3,3,3,3,3,3,
	3,3,3,3,3,3,3,3,
	5,5,5,5,5,5,5,5,
	6,6,6,6,6,6,6,6,
	7,7,7,7,7,7,7,7,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

static char pawn_maps[3][2][64];

U64 passed_pawn_files[8];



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
	memcpy(pawn_maps[OPENING][BLACK], opening_pawn_map, 64 * sizeof(U8));
	memcpy(pawn_maps[MIDDLEGAME][BLACK], opening_pawn_map, 64 * sizeof(U8));
	memcpy(pawn_maps[ENDGAME][BLACK], opening_pawn_map, 64 * sizeof(U8));
	// flip
	for (int sqr=a8; sqr<=h1; sqr++) {
		pawn_maps[OPENING][WHITE][sqr] = pawn_maps[OPENING][BLACK][63 - (sqr)];
		pawn_maps[MIDDLEGAME][WHITE][sqr] = pawn_maps[MIDDLEGAME][BLACK][63 - (sqr)];
		pawn_maps[ENDGAME][WHITE][sqr] = pawn_maps[ENDGAME][BLACK][63 - (sqr)];
	}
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
	const U64 enemy_pieces_no_pawns = enemy_bb ^ opposite_pawns;

	const U16 king_sqr = position->king_squares[turn];
	const U16 enemy_king_sqr = position->king_squares[!turn];
	U64 king_control_squares = piece_attacks[KING][king_sqr];

	U64 pawns_iter = pawns;

	while (pawns_iter) {
		int square = pop_lsb(&pawns_iter);
		pawn_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		pawn_defenders[turn] += in_attack_range[king_sqr][square];
		// pawn map
		eval += pawn_maps[gamestate][turn][square] * 150;

		// doubled pawns and tripled pawns
		U64 similar_pawns;
		if (turn == WHITE) {
			similar_pawns = span_front_north(square_bb(square));
		} else {
			similar_pawns = span_front_south(square_bb(square));
		}
		similar_pawns &= pawns;
		eval -= pop_count(similar_pawns) * 250;
		// give a bonus if the pawn is defended by the king in the endgame
		if (gamestate == ENDGAME && get_bit(king_control_squares, square)) {
			eval += 125;
		}
		// passed pawns 1k6/8/3p4/pK1P1p2/P2P1P2/8/8/8 b - - 7 4
		//U64 span = turn == WHITE ? span_front_north(square_bb(square)) : span_front_south(square_bb(square));
		U64 blocking_pawns = opposite_pawns;
		if (turn == WHITE) {
			blocking_pawns &= span_front_north(square_bb(square));
		} else {
			blocking_pawns &= span_front_south(square_bb(square));
		}
		if (blocking_pawns == 0) {
			// can pawn safely promote?
			if (gamestate == ENDGAME) {
				int safely_promote;
				int promo_square = (turn == WHITE) ? (square % 8) : (square % 8) + 56;
				int moves_for_enemy_king = chebyshev_dist[promo_square][position->king_squares[!turn]];
				int dist = chebyshev_dist[promo_square][square];
				safely_promote = MIN(5, dist) < moves_for_enemy_king - (position->turn==turn ? 0 : 1);

				U64 enemy_piece_bb = enemy_bb ^ (position->pieceBB[KING] | position->pieceBB[PAWN]);
				int enemy_piece_count = pop_count(enemy_piece_bb);
				
				if (enemy_piece_count <= 3 && safely_promote) {
					if (enemy_piece_count == 2) {
						eval += 650;
					} else if (enemy_piece_count == 1) {
						eval += 1250;
					} else {
						eval += 5000;
					}
				} else {
					eval += 550;
				}
			} else if (gamestate == MIDDLEGAME) {
				eval += 325;
			} else {
				eval += 200;
			}
		}
		eval += 1000;
	}

	// king control over pawn blockers
	// this should be just king pawn endgame lol
	// if (gamestate == ENDGAME) {
	// 	if (king_control_squares & passed_pawn_blockers) {
	// 		eval += 1500;
	// 	}
	// }


	U64 rooks = position->pieceBB[ROOK] & color_bb;
	while (rooks) {
		U16 square = pop_lsb(&rooks);
		piece_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		piece_defenders[turn] += in_attack_range[king_sqr][square];
		// bonus for pieces it xrays
		U64 pseudo = piece_attacks[ROOK][square];
		eval += pop_count(pseudo & enemy_pieces_no_pawns) * 75;
		
		// bonus for squares it controls
		U64 att = attacks_bb(ROOK, square, position->pieceBB[ANY]);
		eval += pop_count(att) * 50;
		U64 file = fileBB(square % 8);
		int opp_pawns_on_file = pop_count(file & opposite_pawns);
		int same_pawns_on_file = pop_count(file & pawns);
		// bonus for open file
		if (opp_pawns_on_file == 0 && same_pawns_on_file == 0) {
			eval += 600;
		}
		// bonus for semi open file - not blocked by own pawns
		else if (opp_pawns_on_file != 0 && same_pawns_on_file == 0) {
			eval += 400;
		}
		// bonus for semi open file - blocked by own pawns
		else if (opp_pawns_on_file == 0 && same_pawns_on_file != 0) {
			eval += 250;
		}
		
		eval += 4500;
	}

	U64 knights = position->pieceBB[KNIGHT] & color_bb;
	while (knights) {
		U16 square = pop_lsb(&knights);
		piece_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		piece_defenders[turn] += in_attack_range[king_sqr][square];
		// bonus for squares it controls
		U64 att = piece_attacks[KNIGHT][square];
		eval += (pop_count(piece_attacks[KNIGHT][square]) - 2) * 175;
		// bonus for pawns it attacks
		eval += pop_count(att & (enemy_bb & ~position->pieceBB[PAWN])) * 100;
		// bonus for pieces it attacks
		eval += pop_count(att & enemy_bb) * 225;
		// bonus for if its protected
		int pawn_defenders = pop_count(pawns & PawnControlBB[turn][square]);
		eval += pawn_defenders * 275;
		eval += 2550;
	}
	U64 bishops = position->pieceBB[BISHOP] & color_bb;
	while (bishops) {
		U16 square = pop_lsb(&bishops);
		piece_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		piece_defenders[turn] += in_attack_range[king_sqr][square];
		// squares it controls
		U64 att = attacks_bb(BISHOP, square, position->pieceBB[ANY]);
		U64 pseudo = piece_attacks[BISHOP][square]; 
		// bonus for squares it controls
		eval += (pop_count(att) - 4) * 100;
		// bonus for pieces it attacks
		eval += (pop_count(att & enemy_bb)) * 125;
		// bonus for pieces it xrays
		eval += pop_count(pseudo & enemy_pieces_no_pawns) * 75;
		// bonus for if its protected
		int pawn_defenders = pop_count(pawns & PawnControlBB[turn][square]);
		eval += pawn_defenders * 250;
		eval += 2750;
	}
	U64 queens = position->pieceBB[QUEEN] & color_bb;
	while (queens) {
		U16 square = pop_lsb(&queens);
		piece_attackers[turn] += in_attack_range[enemy_king_sqr][square];
		piece_defenders[turn] += in_attack_range[king_sqr][square];
		// squares it controls
		U64 att = attacks_bb(QUEEN, square, position->pieceBB[ANY]);
		U64 pseudo = piece_attacks[QUEEN][square]; 
		// bonus for squares it controls
		eval += (pop_count(att) - 7) * 50;
		// bonus for pieces it attacks
		eval += (pop_count(att & enemy_bb)) * 75;
		// bonus for pieces it xrays
		eval += pop_count(pseudo & enemy_pieces_no_pawns) * 60;
		eval += 8000;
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
	int blackMaterial = 0;
	int whiteMaterial = 0;

	memset(pawn_attackers, 0, 2 * sizeof(int));
	memset(pawn_defenders, 0, 2 * sizeof(int));
	memset(piece_attackers, 0, 2 * sizeof(int));
	memset(piece_defenders, 0, 2 * sizeof(int));

	
	//pure materialistic evaluation
	
	// int material[2] = {0};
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

	whiteMaterial = CountEval(pos, WHITE);
	blackMaterial = CountEval(pos, BLACK);
	
	const U16 white_king = pos->king_squares[WHITE];
	const U16 black_king = pos->king_squares[BLACK];

	// Castling bonus for opening and middlegame
	if (gamestate == OPENING || gamestate == MIDDLEGAME) {
		if (pos->st->castled & BLACK_CASTLED) {
			blackMaterial += 650;
		} else {
			if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) == 0) {
				blackMaterial -= 350;
			} if ((pos->st->castling_rights ^ BLACK_CASTLE_QUEENSIDE) == 0) {
				blackMaterial -= 350;
			}
		}

		if (pos->st->castled & WHITE_CASTLED) {
			whiteMaterial += 650;
		} else {
			if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) == 0){
				whiteMaterial -= 350;
			} if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) == 0) {
				whiteMaterial -= 350;
			}
		}
	}
	
	if (gamestate == ENDGAME) {
		// usher king to edge of board in endgame
		if (whiteMaterial - blackMaterial > 6000) {
			whiteMaterial += DistanceToCenter(black_king) * 800;
		} else if (blackMaterial - whiteMaterial > 6000) {
			blackMaterial += DistanceToCenter(white_king) * 800;
		} else {
			// if position is in balance how active are the kings?
		 	whiteMaterial += (4 - DistanceToCenter(white_king)) * 1000;
		 	blackMaterial += (4 - DistanceToCenter(black_king)) * 1000;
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
	whiteMaterial += get_attack_surplus_bonus(white_attack_surplus);
	blackMaterial += get_attack_surplus_bonus(black_attack_surplus);
	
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
		return whiteMaterial - blackMaterial;
	}
	else {
		return blackMaterial - whiteMaterial;
	}
}