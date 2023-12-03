#include "Evaluate.h"
#include "Position.h"
#include <stdlib.h>
#include <stdio.h>


#define OPENING 0
#define MIDDLEGAME 1
#define ENDGAME 2


// things that go into evaluation
// 1. material
// 2. pieces in center of board (besides rook)
// 3. pawns in center of board
// 4. pawns being close to promotion

// remember this is upside down!!!
const char pawn_map[] = {
	0,0,0,0,0,0,0,0,
	1,2,2,2,2,2,2,1,
	1,2,2,4,4,2,2,1,
	1,2,4,6,6,4,2,1,
	1,2,4,6,6,4,2,1,
	2,3,2,4,4,2,2,2,
	7,7,7,7,7,7,7,7,
	9,9,9,9,9,9,9,9
};



int piece_values[PIECE_COUNT] = {
	0,
	1000,
	3000,
	5000,
	3250,
	9250,
	7777777
};

int positions_calculated = 0;

void EvalSystemInit() {
	/*
	CArray arr;
	CArray_init(&arr, sizeof(Move));
	Position pos;
	PositionInit(&pos);

	for (int i = 0; i < 64; i++) {
		CArray_clear(&arr);
		PositionPutPiece(&pos, KNIGHT | PIECE_WHITE, i);
		GenerateAttackBitboard(&pos, &pos.bb_control, &arr, PIECE_WHITE);
		PositionRemovePiece(&pos, i);
		knight_control_map[i] = arr.size;
		
		CArray_clear(&arr);
		PositionPutPiece(&pos, QUEEN | PIECE_WHITE, i);
		GenerateAttackBitboard(&pos, &pos.bb_control, &arr, PIECE_WHITE);
		PositionRemovePiece(&pos, i);
		queen_control_map[i] = arr.size;
		
		CArray_clear(&arr);
		PositionPutPiece(&pos, BISHOP | PIECE_WHITE, i);
		GenerateAttackBitboard(&pos, &pos.bb_control, &arr, PIECE_WHITE);
		PositionRemovePiece(&pos, i);
		bishop_control_map[i] = arr.size;
	}

	CArray_terminate(&arr);	
	*/
}


static int CountEval(Position* position, Color turn, int* major_count, int* minor_count, int* passed_bonus) {
	int eval = 0;
	U64 color_bb = position->colorBB[turn];
	U64 enemy_bb = position->colorBB[!turn];
	U64 pawns = position->pieceBB[PAWN] & color_bb;
	while (pawns) {
		int square = lsb(pawns);
		pop_bit(pawns, square);

		eval += 1000;
		if (turn == WHITE) {
			eval += (pawn_map[63 - (square)]-3) * 150;
		} else {
			eval += (pawn_map[square]-3) * 150;
		}

		int row = square % 8;
		// doubled pawns
		U64 similar_pawns = (position->pieceBB[PAWN] & position->colorBB[turn]) ^ square_bb(square);
		similar_pawns &= (FileABB << row);
		if (more_than_one(similar_pawns)) {
			eval -= 250;
		}
		// see if pawn is defended by another pawn
		// Pawn chains: this implementation is too slow. must be optimized
		
		/*
		int pawn_protectors = attackers_to(position, square, 0ULL) & similar_pawns;
		if (pawn_protectors) {
			if (more_than_one(pawn_protectors)) {
				eval += 250;
			} else {
				eval += 150;
			}
		}
		*/

		// passed pawns
		U64 opposite_pawns = position->pieceBB[PAWN] & position->colorBB[!turn];
		if ((opposite_pawns & (FileABB << row)) == 0) {
			(*passed_bonus) = 50;
			int right_side_passed = 0;
			int left_side_passed = 0;
			if ((row == 7) || (opposite_pawns & (FileABB << (row + 1))) == 0) {
				right_side_passed = 1;
			} if ((row == 0) || (opposite_pawns & (FileABB << (row - 1))) == 0) {
				left_side_passed = 1;
			}
			if (left_side_passed && right_side_passed) {
				(*passed_bonus) += 450;
			} else if (left_side_passed || right_side_passed) {
				(*passed_bonus) += 300;
			}
		}
	}
	U64 rooks = position->pieceBB[ROOK] & color_bb;
	while (rooks) {
		U16 square = lsb(rooks);
		pop_bit(rooks, square);
		(*major_count)++;
		U64 blocking_pieces = position->pieceBB[ANY];
		// open or semi open files
		blocking_pieces &= (FileABB << (square % 8));
		blocking_pieces &= turn == WHITE ? ~(Rank1BB) : ~(Rank7BB);
		int cnt = 0;
		while (blocking_pieces) {
			pop_lsb_discard(&blocking_pieces);
			cnt++;
		}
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
				eval += 375;
			}
			else if (pop == 1) {
				eval += 250;
			} else {
				eval += 100;
			}
		}
		eval += pop_count(att) * 75;
	}
	U64 knights = position->pieceBB[KNIGHT] & color_bb;
	while (knights) {
		(*minor_count)++;
		U16 square = lsb(knights);
		pop_lsb_discard(&knights);
		int kn_eval = 3000 + ((knight_control_map[square] - 5) * 120);

		U64 att = precomputed_knight_moves[square] & position->colorBB[!turn];
		kn_eval += pop_count(att) * 60;
		eval += kn_eval;
	}
	U64 bishops = position->pieceBB[BISHOP] & color_bb;
	while (bishops) {
		(*minor_count)++;
		U16 square = lsb(bishops);
		pop_lsb_discard(&bishops);
		// squares it controls
		U64 att = attacks_bb(BISHOP, square, position->pieceBB[ANY]);
		eval += (pop_count(att) - 4) * 100;
		eval += (pop_count(att & position->colorBB[!turn])) * 75;
		eval += 3250;
	}
	U64 queens = position->pieceBB[QUEEN] & color_bb;
	while (queens) {
		(*major_count)++;
		pop_lsb_discard(&queens);
		eval += 9000;
	}

	return eval;
}


static int CalcEvalOpponentKingDriveToEdge(U16 king_pos) {
	int opponentKingFile = king_pos % 8;
	int opponentKingRank = king_pos / 8;
	int opponentKingDistToCenterFile = MAX(3 - opponentKingFile, opponentKingFile - 4);
	int opponentKingDistToCenterRank = MAX(3 - opponentKingRank, opponentKingRank - 4);
	int opponentKingDistToCenter = opponentKingDistToCenterFile + opponentKingDistToCenterRank;
	return opponentKingDistToCenter;
}


int FlatEvaluate(Position *pos) {
	int blackMaterial = 0;
	int whiteMaterial = 0;

	
	//pure materialistic evaluation
	
	//int material[2] = {0};
	//for (int color = 0; color < 2; color++) {
	//	U64 pieces = pos->colorBB[color];
	//	while (pieces) {
	//		int sqr = pop_lsb(&pieces);
	//		PieceType pt = PositionGetPiece(pos, sqr);
	//		switch (pt) {
	//		case PAWN:
	//			material[color] += 1000;
	//			break;
	//		case KNIGHT:
	//			material[color] += 3000;
	//			break;
	//		case QUEEN:
	//			material[color] += 9250;
	//			break;
	//		case ROOK:
	//			material[color] += 5000;
	//			break;
	//		case BISHOP:
	//			material[color] += 3000;
	//			break;
	//		}
	//	}
	//}
	//if (pos->turn == WHITE) {
	//	return material[0] - material[1];
	//} else {
	//	return material[1] - material[0];
	//}
	
	
	int white_majors = 0;
	int white_minors = 0;
	int black_majors = 0;
	int black_minors = 0;

	int white_passed_pawn_bonus = 0;
	int black_passed_pawn_bonus = 0;

	whiteMaterial = CountEval(pos, WHITE, &white_majors, &white_minors, &white_passed_pawn_bonus);
	blackMaterial = CountEval(pos, BLACK, &black_majors, &black_minors, &black_passed_pawn_bonus);

	int piece_count_total = white_minors + black_minors + white_majors + black_majors;
	
	int gamestate = OPENING;
	if (piece_count_total <= 8) {
		gamestate = ENDGAME;
	} else if (piece_count_total <= 10) {
		gamestate = MIDDLEGAME;
	}

	
	const U16 white_king = pos->king_squares[WHITE];
	const U16 black_king = pos->king_squares[BLACK];

	// Castling bonus for opening and middlegame
	if (gamestate == OPENING || gamestate == MIDDLEGAME) {
		if (pos->castled & BLACK_CASTLED) {
			blackMaterial += 1500;
		}
		else {
			if (pos->castling_rights ^ BLACK_CASTLE_KINGSIDE) {
				blackMaterial -= 250;
			} if (pos->castling_rights ^ BLACK_CASTLE_QUEENSIDE) {
				blackMaterial -= 250;
			}
		}

		if (pos->castled & WHITE_CASTLED) {
			whiteMaterial += 1500;
		}
		else {
			if (pos->castling_rights ^ WHITE_CASTLE_KINGSIDE) {
				whiteMaterial -= 250;
			} if (pos->castling_rights ^ WHITE_CASTLE_QUEENSIDE) {
				whiteMaterial -= 250;
			}
		}
	}
	
	if (gamestate == ENDGAME) {
		// passed pawn bonus in endgame
		white_passed_pawn_bonus *= 3;
		black_passed_pawn_bonus *= 3;
		whiteMaterial += white_passed_pawn_bonus;
		blackMaterial += black_passed_pawn_bonus;
		// usher king to edge of board in endgame
		if (whiteMaterial - blackMaterial > 5000) {
			whiteMaterial += CalcEvalOpponentKingDriveToEdge(black_king) * 800;
		} else if (blackMaterial - whiteMaterial > 5000) {
			blackMaterial += CalcEvalOpponentKingDriveToEdge(white_king) * 800;
		}
		U64 white_pawns = pos->pieceBB[PAWN] & pos->colorBB[WHITE];
		while (white_pawns) {
			int sqr = pop_lsb(&white_pawns);
			whiteMaterial += num_squares_to_edge[sqr][0] * 600;
		}
		U64 black_pawns = pos->pieceBB[PAWN] & pos->colorBB[BLACK];
		while (black_pawns) {
			int sqr = pop_lsb(&black_pawns);
			blackMaterial += num_squares_to_edge[sqr][1] * 600;
		}
	}
	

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
		whiteMaterial += 250;
		return whiteMaterial - blackMaterial;
	}
	else {
		blackMaterial += 250;
		return blackMaterial - whiteMaterial;
	}
}