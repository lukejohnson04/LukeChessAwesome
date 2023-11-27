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
	1,2,3,4,4,3,2,1,
	1,3,3,5,5,3,3,1,
	1,2,6,9,9,6,3,1,
	1,2,5,7,7,5,2,1,
	3,3,4,5,5,4,3,3,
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

static int CountEval(Position* position, U64* head, Color turn, int* major_count, int *minor_count, int *passed_bonus) {
	int eval = 0;
	U64 pawns = *(head + 1);
	while (pawns) {
		int square = pop_lsb(&pawns);
		eval += 1000;
		if (turn == WHITE) {
			eval += pawn_map[63 - (square)] * 75;
		} else {
			eval += pawn_map[square] * 75;
		}
		// passed pawns
		U64 opposite_pawns = turn == WHITE ? position->blackPawns : position->whitePawns;
		int row = square % 8;
		if ((opposite_pawns & (FileABB << row)) == 0) {
			*passed_bonus = 100;
			int right_side_passed = 0;
			int left_side_passed = 0;
			if ((row == 7) || (opposite_pawns & (FileABB << (row + 1))) == 0) {
				right_side_passed = 1;
			} if ((row == 0) || (opposite_pawns & (FileABB << (row - 1))) == 0) {
				left_side_passed = 1;
			}
			if (left_side_passed && right_side_passed) {
				*passed_bonus += 1125;
			} else if (left_side_passed || right_side_passed) {
				*passed_bonus += 300;
			}
		}
	}
	U64 rooks = *(head + 2);
	while (rooks) {
		int square = pop_lsb(&rooks);
		(*major_count)++;
		U64 blocking_pieces = position->white_all & position->black_all;
		// open or semi open files
		blocking_pieces &= (FileABB << (square % 8));
		blocking_pieces &= turn == WHITE ? ~(Rank1BB & Rank2BB) : ~(Rank7BB & Rank8BB);
		int cnt = 0;
		while (blocking_pieces) {
			pop_lsb(&blocking_pieces);
			cnt++;
		}
		if (cnt == 2) {
			eval += 150;
		}
		else if (cnt == 1) {
			eval += 450;
		}
		eval += 5000;
		// how many pieces you're controlling?
		U64 att = attacks_bb(ROOK, square, position->pieceBB[ANY]);
		eval += pop_count(att) * 225;
	}
	U64 knights = *(head + 3);
	while (knights) {
		(*minor_count)++;
		int square = pop_lsb(&knights);
		eval += 3000 + ((knight_control_map[square]-3) * 100);

		U64 att = precomputed_knight_moves[square] & position->colorBB[!turn];
		eval += pop_count(att) * 125;
	}
	U64 bishops = *(head + 4);
	while (bishops) {
		(*minor_count)++;
		int square = pop_lsb(&bishops);
		// squares it controls
		U64 att = attacks_bb(BISHOP, square, position->pieceBB[ANY]^square_bb(square));
		eval += (pop_count(att) - 4) * 150;
		eval += (pop_count(att & position->colorBB[!turn])) * 225;
		eval += 3250;
	}
	U64 queens = *(head + 5);
	while (queens) {
		(*major_count)++;
		int square = pop_lsb(&queens);
		eval += 9000;
	}

	return eval;
}

int CalcEvalOpponentKingDriveToEdge(char king_pos) {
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
	
	int white_majors = 0;
	int white_minors = 0;
	int black_majors = 0;
	int black_minors = 0;

	int white_passed_pawn_bonus = 0;
	int black_passed_pawn_bonus = 0;

	whiteMaterial = CountEval(pos, &pos->white_all, WHITE, &white_majors, &white_minors, &white_passed_pawn_bonus);
	blackMaterial = CountEval(pos, &pos->black_all, BLACK, &black_majors, &black_minors, &black_passed_pawn_bonus);

	int piece_count_total = white_minors + black_minors + white_majors + black_majors;
	
	int gamestate = OPENING;
	if (piece_count_total <= 8) {
		gamestate = ENDGAME;
	} else if (piece_count_total <= 10) {
		gamestate = MIDDLEGAME;
	}

	
	char white_king = lsb(pos->whiteKing);
	char black_king = lsb(pos->blackKing);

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
	
	U64 white_pieces = pos->white_all;

	while (white_pieces) { 
		char sqr = pop_lsb(&white_pieces);
		int bonus = 0;
		int dist = MAX(abs((sqr / 8) - (black_king / 8)), abs((sqr % 8) - (black_king % 8)));
		if (dist==3) {
			bonus += 200;
		} else if (dist <= 2) {
			bonus += 350;
		} if (sqr & pos->whitePawns) {
			bonus /= 2;
		}
		// king safety
		whiteMaterial += bonus;
	}
	U64 black_pieces = pos->black_all;
	while (black_pieces) {
		char sqr = pop_lsb(&black_pieces);
		int bonus = 0;
		int dist = MAX(abs((sqr / 8) - (white_king / 8)), abs((sqr % 8) - (white_king % 8)));
		if (dist == 3) {
			bonus += 200;
		}
		else if (dist <= 2) {
			bonus += 350;
		}if (sqr & pos->whitePawns) {
			bonus /= 2;
		}
		blackMaterial += bonus;
	}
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
	
	return whiteMaterial - blackMaterial;
}