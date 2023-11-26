#include "GenerateMoves.h"
#include "Position.h"
#include "Bitboard.h"


/*
static Bitboard sq_to_bb(char sq) {
	return (1ULL << sq);
}

static Bitboard GenKingMoves(Position *pos, char startSquare, CArray *candidates);
static Bitboard GenKnightMoves(Position *pos, char startSquare, CArray* moves);
*/

/*
inline void CheckAndAddMove(CArray* moves, Position *pos, char from, char to) {
	if (moves != NULL) {
		uint16_t candidate = CreateMove(from, to);
		CArray_push_back(moves, &candidate);

		//if (PositionIsLegal(pos, candidate)) {
		//}
	}
}

inline int helper(char from, char to, Position *position, Bitboard color_board, Bitboard o_board, Bitboard* attack_board, CArray* candidates) {
	Bitboard pos_to_bb = sq_to_bb(to);
	if (color_board & pos_to_bb) {
		return -1;
	}
	*attack_board |= pos_to_bb;

	uint16_t move = CreateMove(from, to);
	if (o_board & pos_to_bb) {
		if (candidates != NULL) {
			if (pos_to_bb & position->bb_pieces[KING]) {
				move |= MOVE_CHECK;
			}
			CArray_push_back(candidates, &move);
		}
		return -1;
	}
	if (candidates != NULL) {
		CArray_push_back(candidates, &move);
	}
	return 0;
}


inline Bitboard GenerateDiagBB(Position *position, char pos, char color, CArray *candidates) {
	Bitboard bb = 0;
	Bitboard c_board = PositionColor(*position, color);
	Bitboard o_board = PositionColor(*position, OTHER_COLOR(color));
	for (int startpos = pos+7; startpos % 8 < pos % 8 && startpos <64; startpos += 7) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	} for (int startpos = pos + 9; startpos % 8 > pos % 8 && startpos < 64; startpos += 9) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	} for (int startpos = pos - 7; startpos % 8 > pos % 8 && startpos >= 0; startpos -= 7) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	} for (int startpos = pos - 9; startpos % 8 < pos % 8 && startpos >= 0; startpos -= 9) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	}
	return bb;
}


inline Bitboard GenerateHorVertBB(Position *position, char pos, char color, CArray *candidates) {
	Bitboard bb = 0;
	// lol..?
	//int shift = pos / 8;
	// first row
	//Bitboard att = 0xFF;
	//att <<= (shift * 8);
	// then col
	//att ^= (FileABB << (pos % 8));
	int row = pos / 8;
	int col = pos % 8;
	Bitboard c_board = PositionColor(*position, color);
	Bitboard o_board = PositionColor(*position, OTHER_COLOR(color));
	for (int startpos = pos+1; startpos < (row + 1) * 8; startpos++) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	}
	for (int startpos = pos - 1; startpos >= row * 8; startpos--) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	}
	for (int startpos = pos + 8; startpos <= 63; startpos+=8) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	}
	for (int startpos = pos - 8; startpos >= 0; startpos -= 8) {
		if (helper(pos, startpos, position, c_board, o_board, &bb, candidates)) break;
	}
	return bb;
}

static void GenerateFromBB(const Position *pos, char from, CArray* moves, Bitboard bb) {
	char to = 0;
	while (bb) {
		to = pop_lsb(&bb);
		uint16_t move = CreateMove(from, to);
		int legal = PositionIsLegal(pos, move);
	}
}


void GenerateMoves(Position pos, CArray arr) {

}



void GenerateAttackBitboard(Position *pos, Bitboard bb_colors[COLOR_CT], CArray *moves, char turn) {
	//Bitboard* candidates = pos.bb_attack_bitboards;
	// Queen
	Bitboard bb = pos->bb_pieces[QUEEN] & PositionColor(*pos,turn);
	memset(bb_colors, 0, COLOR_CT * sizeof(Bitboard));
	int ct = 0;
	while (bb) {
		char from = pop_lsb(&bb);
		Bitboard q_bb = GenerateHorVertBB(pos, from, turn, moves) | GenerateDiagBB(pos, from, turn, moves);
		bb_colors[ColorToIndex(turn)] |= q_bb;
	}
	// Bishop
	bb = pos->bb_pieces[BISHOP] & PositionColor(*pos, turn);
	while (bb) {
		char from = pop_lsb(&bb);
		Bitboard b_bb = GenerateDiagBB(pos, from, turn, moves);
		bb_colors[ColorToIndex(turn)] |= b_bb;
	}
	// Rook
	bb = pos->bb_pieces[ROOK] & PositionColor(*pos, turn);
	while (bb) {
		char from = pop_lsb(&bb);
		Bitboard r_bb = GenerateHorVertBB(pos, from, turn, moves);
		bb_colors[ColorToIndex(turn)] |= r_bb;
	}
	// Knight
	bb = pos->bb_pieces[KNIGHT] & PositionColor(*pos, turn);
	while (bb) {
		char from = pop_lsb(&bb);
		Bitboard resp = GenKnightMoves(pos, from, moves);
		bb_colors[ColorToIndex(turn)] |= resp;
	}
	// King
	// BTW u dont need to call positioncolor every line lol
	bb = pos->bb_pieces[KING] & PositionColor(*pos, turn);
	if (bb) {
		char from = pop_lsb(&bb);
		Bitboard king_moves = GenKingMoves(pos, from, moves);
		bb_colors[ColorToIndex(turn)] |= king_moves;
	}

	// Pawn
	bb = pos->bb_pieces[PAWN] & PositionColor(*pos, turn);
	Bitboard opponents = PositionColor(*pos, OTHER_COLOR(turn));
	while (bb) {
		char from = pop_lsb(&bb);
		if (turn == PIECE_WHITE) {
			if (pos->board[from + 8] == PIECE_NONE) {
				CheckAndAddMove(moves, pos, from, from + 8);
				if (from / 8 == 1 && pos->board[from + 16] == PIECE_NONE) {
					CheckAndAddMove(moves, pos, from, from + 16);
				}
			} if (from % 8 != 7) {
				bb_colors[ColorToIndex(turn)] |= sq_to_bb(from + 9);
				if (pos->board[from + 9] & OTHER_COLOR(turn)) {
					CheckAndAddMove(moves, pos, from, from + 9);
				}
			} if (from % 8 != 0) {
				bb_colors[ColorToIndex(turn)] |= sq_to_bb(from + 7);
				if (pos->board[from + 7] & OTHER_COLOR(turn)) {
					CheckAndAddMove(moves, pos, from, from + 7);
				}
			}
		} else {
			if (pos->board[from - 8] == PIECE_NONE) {
				CheckAndAddMove(moves, pos, from, from - 8);
				if (from / 8 == 6 && pos->board[from - 16] == PIECE_NONE) {
					CheckAndAddMove(moves, pos, from, from - 16);
				}
			} if (from % 8 != 0) {
				bb_colors[ColorToIndex(turn)] |= sq_to_bb(from - 9);
				if (pos->board[from - 9] & OTHER_COLOR(turn)) {
					CheckAndAddMove(moves, pos, from, from - 9);
				}
			} if (from % 8 != 7) {
				bb_colors[ColorToIndex(turn)] |= sq_to_bb(from - 7);
				if (pos->board[from - 7] & OTHER_COLOR(turn)) {
					CheckAndAddMove(moves, pos, from, from - 7);
				}
			}
		}
	}
	//for (int i = 1; i < PIECE_COUNT; i++) {
	//	attack_bbs[PIECES_ALL] |= attack_bbs[i];
	//}
	if (moves == NULL) {
		return;
	}
	int st_size = moves->size;
	for (size_t i = 0; i < moves->size; i++) {
		uint16_t move = *(uint16_t*)CArray_get(moves, i);
		PositionMakeMove(pos, move);
		if (PositionIsCheck(pos, turn)) {
			//PositionOutputDebug(*pos);
			//DebugOutputBB(pos->bb_color[ColorToIndex(OTHER_COLOR(turn))]);
			CArray_remove(moves, i);
			i--;
		}
		PositionUnmakeMove(pos, move);
	}
	if (st_size - moves->size > 10) {
		//printf("Removed %d illegal moves\n", st_size - moves->size);
	}
	//DebugOutputBB(candidates[PIECES_ALL]);
	//Bitboard king_bb = pos.bb_pieces[KING] & PositionColor(pos, OTHER_COLOR(turn));
	//if (king_bb & attacked_squares) {
	//	printf("King is in check!\n");
	//}
}

static Bitboard GenKingMoves(Position *pos, char startSquare, CArray *candidates) {
	Bitboard res = 0;
	Bitboard same_pieces = PositionColor(*pos, pos->current_turn);
	int z;
	if (candidates != NULL) {
		z = candidates->size;
	}
	Bitboard f = sq_to_bb(startSquare + 1);
	if (startSquare % 8 != 7) {
		if (!(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare + 1);
		}
		f = sq_to_bb(startSquare + 9);
		if (startSquare + 9 < 64 && !(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare + 9);
		}
	} 

	f = sq_to_bb(startSquare + 8);
	if (startSquare + 8 < 64) {
		if (!(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare + 8);
		}
		f = sq_to_bb(startSquare + 7);
		if ((startSquare + 7)%8 < (startSquare%8) && !(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare + 7);
		}
	}
	f = sq_to_bb(startSquare - 1);
	if (startSquare % 8 != 0) {
		if (!(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare - 1);
		}
		f = sq_to_bb(startSquare - 9);
		if (startSquare - 9 >= 0 && !(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare - 9);
		}
	}
	f = sq_to_bb(startSquare - 8);
	if (startSquare - 8 >= 0) {
		if (!(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare - 8);
		}
		f = sq_to_bb(startSquare - 7);
		if ((startSquare-7) % 8 > 0 && !(same_pieces & f)) {
			res |= f;
			CheckAndAddMove(candidates, pos, startSquare, startSquare - 7);
		}
	}
	return res;
}


static Bitboard GenKnightMoves(Position *pos, char startSquare, CArray *moves) {
	Bitboard res = 0;
	char toSquare = startSquare + 6;
	Bitboard col = PositionColor(*pos, pos->current_turn);
	if (toSquare <= 63 && toSquare % 8 < startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare + 15;
	if (toSquare <= 63 && toSquare % 8 < startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare + 17;
	if (toSquare <= 63 && toSquare % 8 > startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare + 10;
	if (toSquare <= 63 && toSquare % 8 > startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}

	toSquare = startSquare - 6;
	if (toSquare >= 0 && toSquare % 8 > startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare - 15;
	if (toSquare >= 0 && toSquare % 8 > startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare - 17;
	if (toSquare >= 0 && toSquare % 8 < startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	toSquare = startSquare - 10;
	if (toSquare >= 0 && toSquare % 8 < startSquare % 8) {
		Bitboard dest = sq_to_bb(toSquare);
		if ((col & sq_to_bb(toSquare)) == 0) {
			res |= dest;
			CheckAndAddMove(moves, pos, startSquare, toSquare);
		}
	}
	return res;
}
*/