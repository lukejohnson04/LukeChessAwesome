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
const char pawn_map[] = {
	0,0,0,0,0,0,0,0,
	1,2,2,2,2,2,2,1,
	1,2,2,3,3,2,2,1,
	1,2,3,7,7,3,2,1,
	1,2,3,6,6,3,2,1,
	3,3,3,4,4,3,3,3,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

const char endgame_pawn_map[] = {
	0,0,0,0,0,0,0,0,
	3,3,3,3,3,3,3,3,
	3,3,3,3,3,3,3,3,
	5,5,5,5,5,5,5,5,
	6,6,6,6,6,6,6,6,
	7,7,7,7,7,7,7,7,
	9,9,9,9,9,9,9,9,
	9,9,9,9,9,9,9,9
};

U64 passed_pawn_files[8];



static const int piece_values[PIECE_COUNT] = {
	0,
	1000,
	3000,
	5000,
	3250,
	9250,
	20000 // don't make this inf, this is just used for MVV LVA
};


int get_piece_value(PieceType pt) {
	return piece_values[pt];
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
}


static int gamestate;


static int chebyshev_dist(U16 sqr_1, U16 sqr_2) {
	return MAX(abs((sqr_1 % 8) - (sqr_2 % 8)), abs((sqr_1 / 8) - (sqr_2 / 8)));
}


static int CountEval(Position* position, Color turn) {
	int eval = 0;
	const U64 color_bb = position->colorBB[turn];
	const U64 enemy_bb = position->colorBB[!turn];
	U64 pawns = position->pieceBB[PAWN] & color_bb;
	const U64 opposite_pawns = position->pieceBB[PAWN] & enemy_bb;

	const U16 king_sqr = position->king_squares[turn];
	U64 king_control_squares = piece_attacks[KING][king_sqr];
	U64 passed_pawn_blockers = 0ULL;

	while (pawns) {
		int square = pop_lsb(&pawns);

		eval += 1000;
		int pawn_map_sqr = turn == WHITE ? (63 - (square)) : square;
		if (gamestate == ENDGAME) {
			eval += (endgame_pawn_map[pawn_map_sqr]-2) * 325;
		} else {
			eval += (pawn_map[pawn_map_sqr]-2) * 150;
		}

		// doubled pawns
		U64 similar_pawns;
		if (turn == WHITE) {
			similar_pawns = span_front_north(square_bb(square));
		} else {
			similar_pawns = span_front_south(square_bb(square));
		}
		similar_pawns &= pawns;
		if (more_than_one(similar_pawns)) {
			eval -= 250;
		}
		// give a bonus if the pawn is defended by the king in the endgame
		if (gamestate == ENDGAME && get_bit(king_control_squares, square)) {
			eval += 225;
		}
		// passed pawns 1k6/8/3p4/pK1P1p2/P2P1P2/8/8/8 b - - 7 4
		//U64 span = turn == WHITE ? span_front_north(square_bb(square)) : span_front_south(square_bb(square));
		U64 blocking_pawns = opposite_pawns & passed_pawn_files[square % 8];
		if (blocking_pawns == 0) {
			// can pawn safely promote?
			int promo_square = (turn == WHITE) ? (square % 8) : (square % 8) + 56;
			int moves_for_enemy_king = chebyshev_dist(position->king_squares[!turn], promo_square);
			int dist = chebyshev_dist(square, promo_square);
			if (gamestate == ENDGAME) {
				if (MIN(5, dist) < moves_for_enemy_king - (position->turn==turn ? 0 : 1)) {
					eval += 3500;
				} else {
					eval += 800;
				}
			} else if (gamestate == MIDDLEGAME) {
				eval += 500;
			} else {
				eval += 300;
			}
		}
		// give a bonus if the king is attacking a stoppage square
		else {
			passed_pawn_blockers |= blocking_pawns;
			// if (gamestate == ENDGAME) {
			// 	if (blocking_pawns & king_control_squares) {
			// 		eval += 1250;
			// 	}
			// }
		}
	}

	// king control over pawn blockers
	if (gamestate == ENDGAME) {
		if (king_control_squares & passed_pawn_blockers) {
			eval += 1500;
		}
	}


	U64 rooks = position->pieceBB[ROOK] & color_bb;
	while (rooks) {
		U16 square = lsb(rooks);
		pop_bit(rooks, square);
		U64 blocking_pieces = position->pieceBB[ANY];
		// open or semi open files
		blocking_pieces &= (FileABB << (square % 8));
		blocking_pieces &= turn == WHITE ? ~(Rank1BB) : ~(Rank7BB);
		int cnt = pop_count(blocking_pieces);
		if (cnt == 1) {
			eval += 150;
		} else if (cnt == 0) {
			eval += 300;
		}
		eval += 5000;
		// x ray king?
		U64 rays = piece_attacks[ROOK][square];
		U64 att = attacks_bb(ROOK, square, position->pieceBB[ANY]);
		if (rays & (position->pieceBB[KING] & enemy_bb)) {
			int pop = pop_count(att);
			if (pop == 0) {
				eval += 275;
			}
			else if (pop == 1) {
				eval += 175;
			} else {
				eval += 75;
			}
		}
		eval += pop_count(att) * 75;
	}
	U64 knights = position->pieceBB[KNIGHT] & color_bb;
	while (knights) {
		U16 square = pop_lsb(&knights);
		int kn_eval = 2750 + (pop_count(piece_attacks[KNIGHT][square]) - 2) * 175;

		//U64 att = piece_attacks[KNIGHT][square] & position->colorBB[!turn];
		//kn_eval += pop_count(att) * 125;
		eval += kn_eval;
	}
	U64 bishops = position->pieceBB[BISHOP] & color_bb;
	while (bishops) {
		U16 square = pop_lsb(&bishops);
		// squares it controls
		U64 att = attacks_bb(BISHOP, square, position->pieceBB[ANY]);
		eval += (pop_count(att) - 4) * 100;
		eval += (pop_count(att & position->colorBB[!turn])) * 75;
		eval += 3000;
	}
	U64 queens = position->pieceBB[QUEEN] & color_bb;
	while (queens) {
		pop_lsb_discard(&queens);
		eval += 9000;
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

static int DistanceToCenter(U16 king_pos) {
	int KingFile = king_pos % 8;
	int KingRank = king_pos / 8;
	int KingDistToCenterFile = MAX(3 - KingFile, KingFile - 4);
	int KingDistToCenterRank = MAX(3 - KingRank, KingRank - 4);
	int KingDistToCenter = KingDistToCenterFile + KingDistToCenterRank;
	return KingDistToCenter;
}


static int get_attack_surplus_bonus(int surplus) {
	if (surplus > 0) {
		if (surplus == 1) {
			return 150;
		} else if (surplus == 2) {
			return 750;
		} else {
			return 1600;
		}
	}
	return 0;
}


int FlatEvaluate(Position *pos) {
	int blackMaterial = 0;
	int whiteMaterial = 0;

	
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

	// attackers around king
	U64 white_pieces = pos->colorBB[WHITE] ^ (pos->pieceBB[PAWN] | pos->pieceBB[KING]);
	U64 black_pieces = pos->colorBB[BLACK] ^ (pos->pieceBB[PAWN] | pos->pieceBB[KING]);
	int white_pieces_near_black_king=0;
	int white_pieces_near_white_king=0;
	int black_pieces_near_white_king=0;
	int black_pieces_near_black_king=0;
	while (white_pieces) {
		U16 sqr = pop_lsb(&white_pieces);
		int attack_dist = chebyshev_dist(sqr, black_king);
		int defend_dist = chebyshev_dist(sqr, white_king);
		if (attack_dist <= 4) {
			white_pieces_near_black_king++;
		} if (defend_dist <= 4) {
			white_pieces_near_white_king++;
		}
	}
	while (black_pieces) {
		U16 sqr = pop_lsb(&black_pieces);
		int attack_dist = chebyshev_dist(sqr, white_king);
		int defend_dist = chebyshev_dist(sqr, black_king);
		if (attack_dist <= 4) {
			black_pieces_near_white_king++;
		} if (defend_dist <= 4) {
			black_pieces_near_black_king++;
		}
	}
	int white_attack_surplus = white_pieces_near_black_king - black_pieces_near_black_king;
	int black_attack_surplus = black_pieces_near_white_king - white_pieces_near_white_king;
	whiteMaterial += get_attack_surplus_bonus(white_attack_surplus);
	blackMaterial += get_attack_surplus_bonus(black_attack_surplus);


	// Defenders and attackers near king
#ifdef PENIS
	if (1 == 0) {
		U64 white_king_bb = pos->pieceBB[KING] & pos->colorBB[WHITE];
		U64 black_king_bb = pos->pieceBB[KING] & pos->colorBB[BLACK];
		int white_king_sqr = lsb(white_king_bb);
		int black_king_sqr = lsb(black_king_bb);

		U64 all_pieces = (pos->pieceBB[ANY] ^ (pos->pieceBB[PAWN] & pos->pieceBB[KING]));
		U64 white_pieces = all_pieces & pos->colorBB[WHITE];
		U64 black_pieces = all_pieces & pos->colorBB[BLACK];

		int white_attackers = 0;
		int white_defenders = 0;
		int black_attackers = 0;
		int black_defenders = 0;
		
		while (white_pieces) {
			U16 sqr = pop_lsb(&white_pieces);
			int attack_dist = MAX(abs((sqr % 8) - (black_king_sqr % 8)), abs((sqr / 8) - (black_king_sqr / 8)));
			int defend_dist = MAX(abs((sqr % 8) - (white_king_sqr % 8)), abs((sqr / 8) - (white_king_sqr / 8)));

			if (defend_dist <= 4) {
				white_defenders++;
			} if (attack_dist <= 4) {
				white_attackers++;
			} else {
				// see if x rays
				PieceType piece = PositionGetPiece(pos, sqr);
				if (piece == BISHOP || piece == ROOK || piece == QUEEN) {
					U64 att_ray = attacks_bb(piece, sqr, 0ULL);
					att_ray &= BetweenBB[sqr][black_king];
					if (att_ray) {
						// x rays but how many pieces are between them?
						att_ray &= (~black_king_bb);
						att_ray &= pos->pieceBB[ANY];
						if (!more_than_one(att_ray)) {
							white_attackers++;
							whiteMaterial += 250;
						}
					}
				}
			}
		}
		while (black_pieces) {
			U16 sqr = pop_lsb(&black_pieces);
			int attack_dist = MAX(abs((sqr % 8) - (white_king_sqr % 8)), abs((sqr / 8) - (white_king_sqr / 8)));
			int defend_dist = MAX(abs((sqr % 8) - (black_king_sqr % 8)), abs((sqr / 8) - (black_king_sqr / 8)));

			if (defend_dist <= 4) {
				black_defenders++;
			} if (attack_dist <= 4) {
				black_attackers++;
			} else {
				// see if x rays
				PieceType piece = PositionGetPiece(pos, sqr);
				if (piece == BISHOP || piece == ROOK || piece == QUEEN) {
					U64 att_ray = attacks_bb(piece, sqr, 0ULL);
					att_ray &= BetweenBB[sqr][white_king];
					if (att_ray) {
						// x rays but how many pieces are between them?
						att_ray &= (~white_king_bb);
						att_ray &= pos->pieceBB[ANY];
						if (!more_than_one(att_ray)) {
							black_attackers++;
							blackMaterial += 250;
						}
					}
				}
			}
		}
		int white_attack_surplus = white_attackers - black_defenders;
		int black_attack_surplus = black_attackers - white_defenders;
		if (white_attack_surplus > 0) {
			// 750, 1250, 1750, 2250
			int bonus = 750;
			while (white_attack_surplus) {
				white_attack_surplus--;
				whiteMaterial += bonus;
				bonus += 500;
			}
		}
		if (black_attack_surplus > 0) {
			// 750, 1250, 1750, 2250
			int bonus = 750;
			while (black_attack_surplus) {
				black_attack_surplus--;
				blackMaterial += bonus;
				bonus += 500;
			}
		}
	}
#endif
	/*
	
	int white_king_pos = lsb(pos->bb_pieces[KING] & PositionColor(*pos, PIECE_WHITE));
	int black_king_pos = lsb(pos->bb_pieces[KING] & PositionColor(*pos, PIECE_BLACK));
	

	for (int square = 0; square<64; square++) {
		int piece = pos->board[square] & PIECE_PLAIN;
		if (piece == KING || piece == PIECE_NONE) {
			continue;
		}
		int val = piece_values[piece];

		if (piece == PAWN) {
			if (pos->board[square] & PIECE_WHITE) {
				val += pawn_map[square] * 20;
			}
			else {
				val += pawn_map[63 - (square)] * 20;
			}
		}
		else if (piece == KNIGHT) {
			val += knight_control_map[square] * 35;
		}
		else if (piece == QUEEN) {
			val += (queen_control_map[square] - 22) * 30;
		} else {
			val += (bishop_control_map[square] - 5) * 40;
		}
		if (pos->board[square] & PIECE_BLACK) {
			//int d = max(abs(square % 8 - white_king_pos % 8), abs(square / 8 - white_king_pos / 8));
			//if (d < 4) {
			//	val += (5 / d) * 250;
			//}
			blackMaterial += val;
		} else {
			//int d = max(abs(square % 8 - black_king_pos % 8), abs(square / 8 - black_king_pos / 8));
			//if (d < 4 && d != 0) {
			//	val += (5 / d) * 250;
			//}
			whiteMaterial += val;
		}
	}
	*/
	if (pos->turn == WHITE) {
		whiteMaterial += 150;
		return whiteMaterial - blackMaterial;
	}
	else {
		blackMaterial += 150;
		return blackMaterial - whiteMaterial;
	}
}