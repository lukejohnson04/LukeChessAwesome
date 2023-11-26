#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include "c_array.h"

const int directions[8] = {
	8, -8, -1, 1, 7, -7, 9, -9
};


U64 precomputed_knight_moves[64];

// not A file constant
const U64 not_a_file = 18374403900871474942ULL;

// not H file constant
const U64 not_h_file = 9187201950435737471ULL;

// not HG file constant
const U64 not_hg_file = 4557430888798830399ULL;

// not AB file constant
const U64 not_ab_file = 18229723555195321596ULL;


#define CAPTURE_PAWN 1
#define CAPTURE_KNIGHT 2
#define CAPTURE_BISHOP 3
#define CAPTURE_ROOK 4
#define CAPTURE_QUEEN 5


char knight_control_map[64];


void print_bitboard(U64 bitboard)
{
	printf("\n");

	// loop over board ranks
	for (int rank = 0; rank < 8; rank++)
	{
		// loop over board files
		for (int file = 0; file < 8; file++)
		{
			// convert file & rank into square index
			int square = rank * 8 + file;

			// print ranks
			if (!file)
				printf("  %d ", 8 - rank);

			// print bit state (either 1 or 0)
			printf(" %d", get_bit(bitboard, square) ? 1 : 0);

		}

		// print new line every rank
		printf("\n");
	}

	// print board files
	printf("\n     a b c d e f g h\n\n");

	// print bitboard as unsigned decimal number
	printf("     Bitboard: %llud\n\n", bitboard);
}




void PositionSystemInit() {
	for (int rank = 0; rank < 8; rank++) {
		for (int file = 0; file < 8; file++) {

			int up = 7 - rank;
			int down = rank;
			int left = file;
			int right = 7 - file;

			int sqr = rank * 8 + file;
			num_squares_to_edge[sqr][0] = up;
			num_squares_to_edge[sqr][1] = down;
			num_squares_to_edge[sqr][2] = left;
			num_squares_to_edge[sqr][3] = right;
			num_squares_to_edge[sqr][4] = min(up, left);
			num_squares_to_edge[sqr][5] = min(down, right);
			num_squares_to_edge[sqr][6] = min(up, right);
			num_squares_to_edge[sqr][7] = min(down, left);

			// knight
			U64 knight_moves = 0ULL;
			U64 knight_pos = 1ULL << sqr;
			if ((knight_pos >> 17) & not_h_file) knight_moves |= (knight_pos >> 17);
			if ((knight_pos >> 15) & not_a_file) knight_moves |= (knight_pos >> 15);
			if ((knight_pos >> 10) & not_hg_file) knight_moves |= (knight_pos >> 10);
			if ((knight_pos >> 6) & not_ab_file) knight_moves |= (knight_pos >> 6);
			
			if ((knight_pos << 17) & not_a_file) knight_moves |= (knight_pos << 17);
			if ((knight_pos << 15) & not_h_file) knight_moves |= (knight_pos << 15);
			if ((knight_pos << 10) & not_ab_file) knight_moves |= (knight_pos << 10);
			if ((knight_pos << 6) & not_hg_file) knight_moves |= (knight_pos << 6);

			precomputed_knight_moves[sqr] = knight_moves;
			
			// how many squares are you controlling?
			int control = 0;
			while (knight_moves) {
				pop_lsb(&knight_moves);
				control++;
			}
			knight_control_map[sqr] = control;
		}
	}
}



void PositionInit(Position* pos) {
	pos->whitePawns = 0ULL;
	pos->whiteRooks = 0ULL;
	pos->whiteKnights = 0ULL;
	pos->whiteBishops = 0ULL;
	pos->whiteQueens = 0ULL;
	pos->whiteKing = 0ULL;

	pos->blackPawns = 0ULL;
	pos->blackRooks = 0ULL;
	pos->blackKnights = 0ULL;
	pos->blackBishops = 0ULL;
	pos->blackQueens = 0ULL;
	pos->blackKing = 0ULL;

	pos->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;
	pos->en_passant_square = 0;
	pos->white_turn = 1;
	pos->is_check = 0;
	pos->castled = 0;
}


U16 CreateMove(char from, char to) {
	U16 res = to;
	res <<= 6;
	res |= from;
	return res;
}


static inline void RecalculateTotalBitmasks(Position *pos) {
	pos->black_all = pos->blackPawns | pos->blackBishops | pos->blackKing | pos->blackKnights | pos->blackQueens | pos->blackRooks;
	pos->white_all = pos->whitePawns | pos->whiteBishops | pos->whiteKing | pos->whiteKnights | pos->whiteQueens | pos->whiteRooks;
}


void PositionMakeMove(Position* pos, U16 move) {
	short capture_type = 0;

	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	U16 special_type = get_special_type(move);
	
	pos->en_passant_square = 0;
	
	if ((from == h1 || to == h1)) {
		pos->castling_rights &= (~WHITE_CASTLE_KINGSIDE);
	} if ((from == h8 || to == h8)) {
		pos->castling_rights &= (~BLACK_CASTLE_KINGSIDE);
	} if ((from == a1 || to == a1)) {
		pos->castling_rights &= (~WHITE_CASTLE_QUEENSIDE);
	} if ((from == a8 || to == a8)) {
		pos->castling_rights &= (~BLACK_CASTLE_QUEENSIDE);
	} if (from == e1) {
		pos->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
	} if (from == e8) {
		pos->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
	}
	
	if (pos->white_turn) {
		// castling
		if (special_type == CASTLING) {
			pop_bit(pos->whiteKing, from);
			if (to == g1) {
				set_bit(pos->whiteKing, g1);

				pop_bit(pos->whiteRooks, h1);
				set_bit(pos->whiteRooks, f1);
			}
			else {
				set_bit(pos->whiteKing, c1);

				pop_bit(pos->whiteRooks, a1);
				set_bit(pos->whiteRooks, d1);
			}
			pos->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
			pos->castled |= WHITE_CASTLED;
		} else if (special_type == PROMOTION) {
			U16 promotion_type = get_promotion_type(move);
			pop_bit(pos->whitePawns, from);
			if (promotion_type == PROMOTE_QUEEN) {
				set_bit(pos->whiteQueens, to);
			} else if (promotion_type == PROMOTE_KNIGHT) {
				set_bit(pos->whiteKnights, to);
			} else if (promotion_type == PROMOTE_BISHOP) {
				set_bit(pos->whiteBishops, to);
			} else if (promotion_type == PROMOTE_ROOK) {
				set_bit(pos->whiteRooks, to);
			}
		} else {		
			if (get_bit(pos->whitePawns, from)) {
				pop_bit(pos->whitePawns, from);
				set_bit(pos->whitePawns, to);
				// en passant square
				if ((from - to) == 16) {
					pos->en_passant_square = from - 8;
				} if (special_type == EN_PASSANT) {
					pop_bit(pos->blackPawns, pos->en_passant_square);
				}
			} if (get_bit(pos->whiteKnights, from)) {
				pop_bit(pos->whiteKnights, from);
				set_bit(pos->whiteKnights, to);
			} else if (get_bit(pos->whiteQueens, from)) {
				pop_bit(pos->whiteQueens, from);
				set_bit(pos->whiteQueens, to);
			} else if (get_bit(pos->whiteBishops, from)) {
				pop_bit(pos->whiteBishops, from);
				set_bit(pos->whiteBishops, to);
			} else if (get_bit(pos->whiteRooks, from)) {
				pop_bit(pos->whiteRooks, from);
				set_bit(pos->whiteRooks, to);
			} else if (get_bit(pos->whiteKing, from)) {
				pop_bit(pos->whiteKing, from);
				set_bit(pos->whiteKing, to);
				pos->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
			}
		}

		// capture black piece
		if (get_bit(pos->black_all, to)) {
			if (get_bit(pos->blackPawns, to)) {
				pop_bit(pos->blackPawns, to);
			}
			else if (get_bit(pos->blackKnights, to)) {
				pop_bit(pos->blackKnights, to);
			}
			else if (get_bit(pos->blackQueens, to)) {
				pop_bit(pos->blackQueens, to);
			}
			else if (get_bit(pos->blackBishops, to)) {
				pop_bit(pos->blackBishops, to);
			}
			else if (get_bit(pos->blackRooks, to)) {
				pop_bit(pos->blackRooks, to);
			}
			else if (get_bit(pos->blackKing, to)) {
				pop_bit(pos->blackKing, to);
			}

			pop_bit(pos->black_all, to);
		}
		pop_bit(pos->white_all, from);
		set_bit(pos->white_all, to);
	}
	else {
		// castling
		if (special_type == CASTLING) {
			pop_bit(pos->blackKing, from);
			if (to == g8) {
				set_bit(pos->blackKing, g8);

				pop_bit(pos->blackRooks, h8);
				set_bit(pos->blackRooks, f8);
			}
			else {
				set_bit(pos->blackKing, c8);
				
				pop_bit(pos->blackRooks, a8);
				set_bit(pos->blackRooks, d8);
			}
			pos->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
			pos->castled |= BLACK_CASTLED;
		} else if (special_type == PROMOTION) {
			U16 promotion_type = get_promotion_type(move);
			pop_bit(pos->blackPawns, from);
			if (promotion_type == PROMOTE_QUEEN) {
				set_bit(pos->blackQueens, to);
			} else if (promotion_type == PROMOTE_KNIGHT) {
				set_bit(pos->blackKnights, to);
			} else if (promotion_type == PROMOTE_BISHOP) {
				set_bit(pos->blackBishops, to);
			} else if (promotion_type == PROMOTE_ROOK) {
				set_bit(pos->blackRooks, to);
			}
		} else {
			if (get_bit(pos->blackPawns, from)) {
				pop_bit(pos->blackPawns, from);
				set_bit(pos->blackPawns, to);
				// en passant square
				if ((to - from) == 16) {
					pos->en_passant_square = from + 8;
				} if (special_type == EN_PASSANT) {
					pop_bit(pos->whitePawns, pos->en_passant_square);
				}
			} else if (get_bit(pos->blackKnights, from)) {
				pop_bit(pos->blackKnights, from);
				set_bit(pos->blackKnights, to);
			}
			else if (get_bit(pos->blackQueens, from)) {
				pop_bit(pos->blackQueens, from);
				set_bit(pos->blackQueens, to);
			}
			else if (get_bit(pos->blackBishops, from)) {
				pop_bit(pos->blackBishops, from);
				set_bit(pos->blackBishops, to);
			}
			else if (get_bit(pos->blackRooks, from)) {
				pop_bit(pos->blackRooks, from);
				set_bit(pos->blackRooks, to);
			}
			else if (get_bit(pos->blackKing, from)) {
				pop_bit(pos->blackKing, from);
				set_bit(pos->blackKing, to);
				pos->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
			}
		}
		// capture white piece
		if (get_bit(pos->white_all, to)) {
			if (get_bit(pos->whitePawns, to)) {
				pop_bit(pos->whitePawns, to);
			}
			else if (get_bit(pos->whiteKnights, to)) {
				pop_bit(pos->whiteKnights, to);
			}
			else if (get_bit(pos->whiteQueens, to)) {
				pop_bit(pos->whiteQueens, to);
			}
			else if (get_bit(pos->whiteBishops, to)) {
				pop_bit(pos->whiteBishops, to);
			}
			else if (get_bit(pos->whiteRooks, to)) {
				pop_bit(pos->whiteRooks, to);
			}
			else if (get_bit(pos->whiteKing, to)) {
				pop_bit(pos->whiteKing, to);
			}
			pop_bit(pos->white_all, to);
		}
		pop_bit(pos->black_all, from);
		set_bit(pos->black_all, to);
	}
	RecalculateTotalBitmasks(pos);
	if (pos->white_turn) {
		pos->white_turn = 0;
	}
	else {
		pos->white_turn = 1;
	}
}


void PositionInitStartPos(Position*pos) {
	
	set_bit(pos->whiteRooks, a1);
	set_bit(pos->whiteKnights, b1);
	set_bit(pos->whiteBishops, c1);
	set_bit(pos->whiteQueens, d1);
	set_bit(pos->whiteKing, e1);
	set_bit(pos->whiteBishops, f1);
	set_bit(pos->whiteKnights, g1);
	set_bit(pos->whiteRooks, h1);

	
	set_bit(pos->whitePawns, a2);
	set_bit(pos->whitePawns, b2);
	set_bit(pos->whitePawns, c2);
	set_bit(pos->whitePawns, d2);
	set_bit(pos->whitePawns, e2);
	set_bit(pos->whitePawns, f2);
	set_bit(pos->whitePawns, g2);
	set_bit(pos->whitePawns, h2);

	
	set_bit(pos->blackPawns, a7);
	set_bit(pos->blackPawns, b7);
	set_bit(pos->blackPawns, c7);
	set_bit(pos->blackPawns, d7);
	set_bit(pos->blackPawns, e7);
	set_bit(pos->blackPawns, f7);
	set_bit(pos->blackPawns, g7);
	set_bit(pos->blackPawns, h7);
	
	set_bit(pos->blackRooks, a8);
	set_bit(pos->blackKnights, b8);
	set_bit(pos->blackBishops, c8);
	set_bit(pos->blackQueens, d8);
	set_bit(pos->blackKing, e8);
	set_bit(pos->blackBishops, f8);
	set_bit(pos->blackKnights, g8);
	set_bit(pos->blackRooks, h8);

	/*
	set_bit(pos->blackKing, a8);
	set_bit(pos->whiteKing, a6);
	set_bit(pos->whiteQueens, b6);
	set_bit(pos->blackPawns, h2);
	*/	
	pos->black_all = (pos->blackPawns | pos->blackBishops | pos->blackKing | pos->blackKnights | pos->blackQueens | pos->blackRooks);
	pos->white_all = (pos->whitePawns | pos->whiteBishops | pos->whiteKing | pos->whiteKnights | pos->whiteQueens | pos->whiteRooks);

	pos->white_turn = 1;
	pos->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;
	pos->en_passant_square = 0;
	pos->castled = 0;
}



CArray *PositionGenerateMoves(Position* position, int is_white) {
	CArray *moves = malloc(sizeof(CArray));
	CArray_init(moves, sizeof(U16));
	// rooks
	U64 rooks = is_white ? position->whiteRooks : position->blackRooks;
	while (rooks) {
		int piece_pos = pop_lsb(&rooks);
		GenerateSlidingMoves(position, piece_pos, is_white, moves, 1, 0);
	}
	// queens
	U64 queens = is_white ? position->whiteQueens : position->blackQueens;
	while (queens) {
		int piece_pos = pop_lsb(&queens);
		GenerateSlidingMoves(position, piece_pos, is_white, moves, 1, 1);
	}
	// bishops
	U64 bishops = is_white ? position->whiteBishops : position->blackBishops;
	while (bishops) {
		int piece_pos = pop_lsb(&bishops);
		GenerateSlidingMoves(position, piece_pos, is_white, moves, 0, 1);
	}
	// Knights.... ugh
	U64 knights = is_white ? position->whiteKnights : position->blackKnights;
	while (knights) {
		int piece_pos = pop_lsb(&knights);
		GenerateKnightMoves(position, piece_pos, is_white, moves);
	}
	U64 pawns = is_white ? position->whitePawns : position->blackPawns;
	while (pawns) {
		int piece_pos = pop_lsb(&pawns);
		GeneratePawnMoves(position, piece_pos, is_white, moves);
	}
	U64 king_bb = is_white ? position->whiteKing : position->blackKing;
	GenerateKingMoves(position, king_bb, is_white, moves);

	return moves;
}


inline int friendly_piece_on_square(Position* position, int target_square, int is_white) {
	if ((is_white && get_bit(position->white_all, target_square)) ||
		(!is_white && get_bit(position->black_all, target_square))) {
		return 1;
	}
	return 0;
}

inline int enemy_piece_on_square(Position* position, int target_square, int is_white) {
	return friendly_piece_on_square(position, target_square, !is_white);
}


void GenerateSlidingMoves(Position *position, int piece_pos, int is_white, CArray *moves, char gen_straight_moves, char gen_diag_moves) {
	// first four directions
	int start_ind = gen_straight_moves ? 0 : 4;
	int end_ind = gen_diag_moves ? 8 : 4;

	for (int direction_ind = start_ind; direction_ind < end_ind; direction_ind++) {
		// loop to end of board
		for (int offset = 0; offset < num_squares_to_edge[piece_pos][direction_ind]; offset++) {
			int target_square = piece_pos + directions[direction_ind] * (offset+1);

			// Check if theres a piece of your own color
			if (friendly_piece_on_square(position, target_square, is_white)) {
				break;
			}

			// add square
			U16 move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
			
			if (enemy_piece_on_square(position, target_square, is_white)) {
				break;
			}
		}
	}
}


void GenerateKnightMoves(Position* position, int piece_pos, int is_white, CArray* moves) {
	U64 attacks = precomputed_knight_moves[piece_pos];
	while (attacks) {
		int target_square = pop_lsb(&attacks);
		if (friendly_piece_on_square(position, target_square, is_white)) {
			continue;
		}
		U16 move = CreateMove(piece_pos, target_square);
		CArray_push_back(moves, &move);
	}
}


static inline void GenerateAndAppendPawnPromotions(U16 move, CArray* moves) {
	move |= PROMOTION;
	U16 queen_promotion = move | PROMOTE_QUEEN;
	U16 knight_promotion = move | PROMOTE_KNIGHT;
	U16 bishop_promotion = move | PROMOTE_BISHOP;
	U16 rook_promotion = move | PROMOTE_ROOK;
	CArray_push_back(moves, &queen_promotion);
	CArray_push_back(moves, &knight_promotion);
	CArray_push_back(moves, &bishop_promotion);
	CArray_push_back(moves, &rook_promotion);
}


void GeneratePawnMoves(Position* position, int piece_pos, int is_white, CArray* moves) {
	U64 all_pieces_bb = position->white_all | position->black_all;
	U16 move;
	if (is_white) {
		if (!get_bit(all_pieces_bb, piece_pos - 8)) {
			move = CreateMove(piece_pos, piece_pos - 8);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				CArray_push_back(moves, &move);
				if (piece_pos / 8 == 6 && get_bit(all_pieces_bb, piece_pos - 16) == 0) {
					move = CreateMove(piece_pos, piece_pos - 16);
					CArray_push_back(moves, &move);
				}
			}
		} if (piece_pos % 8 != 0 && (get_bit(position->black_all, piece_pos - 9) || piece_pos - 9 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos - 9);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos - 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				CArray_push_back(moves, &move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->black_all, piece_pos - 7) || piece_pos - 7 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos - 7);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos - 7 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				CArray_push_back(moves, &move);
			}
		}
	}
	else {
		if (get_bit(all_pieces_bb, piece_pos + 8) == 0) {
			move = CreateMove(piece_pos, piece_pos + 8);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			}
			else {
				CArray_push_back(moves, &move);
				if (piece_pos / 8 == 1 && get_bit(all_pieces_bb, piece_pos + 16) == 0) {
					move = CreateMove(piece_pos, piece_pos + 16);
					CArray_push_back(moves, &move);
				}
			}
		} if (piece_pos % 8 != 0 && (get_bit(position->white_all, piece_pos + 7) || piece_pos + 7 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos + 7);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos + 7 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				CArray_push_back(moves, &move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->white_all, piece_pos + 9) || piece_pos + 9 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos + 9);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos + 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				CArray_push_back(moves, &move);
			}
		}
	}
}

void GenerateKingMoves(Position* position, U64 king_bb, int is_white, CArray* moves) {
	U16 move;
	char piece_pos = lsb(king_bb);

	int target_square;
	if ((piece_pos + 1) % 8 != 0) {
		target_square = piece_pos + 1;
		if (!friendly_piece_on_square(position, target_square, is_white)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos + 9 < 64) {
			target_square = piece_pos + 9;
			if (!friendly_piece_on_square(position, target_square, is_white)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos + 8 < 64) {
		target_square = piece_pos + 8;
		if (!friendly_piece_on_square(position, target_square, is_white)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos % 8 != 0) {
			target_square = piece_pos + 7;
			if (!friendly_piece_on_square(position, target_square, is_white)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos % 8 != 0) {
		target_square = piece_pos - 1;
		if (!friendly_piece_on_square(position, target_square, is_white)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos - 9 > 0) {
			target_square = piece_pos - 9;
			if (!friendly_piece_on_square(position, target_square, is_white)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos - 8 > 0) {
		target_square = piece_pos - 8;
		if (!friendly_piece_on_square(position, target_square, is_white)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos % 8 != 7) {
			target_square = piece_pos - 7;
			if (!friendly_piece_on_square(position, target_square, is_white)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	}
	// castling
	
	// kingside
	const int KINGSIDE_RIGHTS = is_white ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	const int QUEENSIDE_RIGHTS= is_white ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	U64 all_pieces = position->white_all | position->black_all;
	if (position->castling_rights & KINGSIDE_RIGHTS) {
		int kingside_g_square;
		int kingside_f_square;
		if (is_white) {
			kingside_g_square = g1;
			kingside_f_square = f1;
		}
		else {
			kingside_g_square = g8;
			kingside_f_square = f8;
		}
		// position startpos moves b1c3 c7c5 g1f3 b8c6 e2e3 a7a6 d2d3 g8f6 c1d2 b7b5 f1e2 d7d6 e1g1 c8g4 h2h3 b5b4 c3b1 g4f3 e2f3 d6d5 f1e1 c6e5 e3e4 d5d4 d2f4 e5f3 d1f3 a8a7 e4e5 f6d5 f4h6
		// when u run this it castles for some reason..?
		if ((all_pieces & (1ULL << kingside_g_square))==0 &&
			(all_pieces & (1ULL << kingside_f_square))==0) {
			// can't castle kingside position startpos moves b1c3 c7c5 g1f3 b8c6 e2e3 a7a6 d2d3 g8f6 c1d2 b7b5 f1e2 d7d6 e1g1 c8g4 h2h3 b5b4 c3b1 g4f3 e2f3 d6d5 f1e1 c6e5 e3e4 d5d4 d2f4 e5f3 d1f3 a8a7 e4e5 f6d5 f4h6
			move = CreateMove(is_white ? e1 : e8, kingside_g_square);
			move |= CASTLING;
			CArray_push_back(moves, &move);
		}
	}
	if (position->castling_rights & QUEENSIDE_RIGHTS) {
		int queenside_c_square;
		int queenside_d_square;
		if (is_white) {
			queenside_c_square = c1;
			queenside_d_square = d1;
		} else {
			queenside_c_square = c8;
			queenside_d_square = d8;
		}
		if ((all_pieces & (1ULL << queenside_c_square)) == 0 &&
			(all_pieces & (1ULL << queenside_d_square)) == 0) {
			move = CreateMove(is_white ? e1 : e8, queenside_c_square);
			move |= CASTLING;
			CArray_push_back(moves, &move);
		}
	}
}


U16 to_sqr(U16 move) {
	U16 ans = move;
	ans >>= 6;
	ans = (ans & 0x3F);
	return ans;
}

U16 from_sqr(U16 move) {
	U16 ans = move;
	ans = (ans & 0x3F);
	return ans;
}


U16 get_promotion_type(U16 move) {
	U16 ans = (move >> 12) & 3;
	ans <<= 12;
	return ans;
}

U16 get_special_type(U16 move) {
	U16 ans = (move >> 14);
	ans <<= 14;
	return ans;
}


static int CheckResponsesForKingCapture(Position* position, U16 king_sqr, int is_white) {
	// Yikes... heres where i need the make move unmake move shit
	CArray *responses = PositionGenerateMoves(position, is_white ? 1 : 0);
	for (int response_ind = 0; response_ind < responses->size; response_ind++) {
		U16 response = *(U16*)CArray_get(responses, response_ind);
		// check if the destination square is the square of the king
		if (to_sqr(response) == king_sqr) {
			CArray_terminate(responses);
			return 1;
		}
	}
	CArray_terminate(responses);
	return 0;
}


static void PositionIsCheck(Position* position, int is_white) {

}

void PositionRemoveIllegalMoves(Position* position, CArray* moves) {
	U64 king_bb = position->white_turn ? position->whiteKing : position->blackKing;

	for (int i = 0; i < moves->size; i++) {
		// this should probably be outer loop
		U16 king_sqr = lsb(king_bb);

		U16 move = *(U16*)CArray_get(moves, i);
		U16 special = get_special_type(move);
		Position copy;
		
		if (special == CASTLING && 1 == 0) {
			int legal = 1;
			memcpy(&copy, position, sizeof(Position));
			// check if you're in check (can't castle out of check)
			CArray *responses = PositionGenerateMoves(&copy, copy.white_turn ? 0 : 1);
			for (int response_ind = 0; response_ind < responses->size; response_ind++) {
				U16 response = *(U16*)CArray_get(responses, response_ind);
				// check if the destination square is the square of the king
				if (to_sqr(response) == king_sqr) {
					legal = 0;
					break;
				}
			}
			CArray_terminate(responses);
			if (!legal) {
				CArray_remove(moves, i);
				i--;
				continue;
			}
			memcpy(&copy, position, sizeof(Position));
			U16 temp_move;
			if (to_sqr(move) == g1) {
				temp_move = CreateMove(e1, f1);
			} else if (to_sqr(move) == c1) {
				temp_move = CreateMove(e1, d1);
			} else if (to_sqr(move) == g8) {
				temp_move = CreateMove(e8, f8);
			} else if (to_sqr(move) == c8) {
				temp_move = CreateMove(e8, d8);
			} else {
				printf("ERROR!ERROR!ERROR!ERROR!\n");
			}
			PositionMakeMove(&copy, temp_move);
			// check if you're in check (can't castle out of check
			responses = PositionGenerateMoves(&copy, copy.white_turn ? 0 : 1);
			for (int response_ind = 0; response_ind < responses->size; response_ind++) {
				U16 response = *(U16*)CArray_get(responses, response_ind);
				// check if the destination square is the square of the king
				if (to_sqr(response) == to_sqr(temp_move)) {
					legal = 0;
					break;
				}
			}
			CArray_terminate(responses);
			if (!legal) {
				CArray_remove(moves, i);
				i--;
				continue;
			}
		}
		


		
		// try some knight bb tomfoolery first things first... cause its fast kinda...
		/*
		U64 knight_bb = position->white_turn ? copy.blackKnights : copy.whiteKnights;
		int legal = 1;
		while (knight_bb) {
			int square = pop_lsb(&knight_bb);
			if (precomputed_knight_moves[square] & king_bb) {
				CArray_remove(moves, i);
				i--;
				legal = 0;
				break;
			}
		}
		if (!legal) {
			break;
		}
		*/

		// Yikes... heres where i need the make move unmake move shit
		// position startpos moves e2e4 f7f5 g1f3 g8f6 f1c4 e7e5 e1g1 f8c5 b1c3

		memcpy(&copy, position, sizeof(Position));
		PositionMakeMove(&copy, move);		
		
		if (get_bit(king_bb, from_sqr(move))) {
			king_sqr = to_sqr(move);
		}
		CArray* responses = PositionGenerateMoves(&copy, copy.white_turn);
		for (int response_ind = 0; response_ind < responses->size; response_ind++) {
			U16 response = *(U16*)CArray_get(responses, response_ind);
			// check if the destination square is the square of the king
			if (to_sqr(response) == king_sqr) {
				//printf("Removed %d to %d\n", from_sqr(move), to_sqr(move));
				CArray_remove(moves, i);
				i--;
				break;
			}
		}
		CArray_terminate(responses);
	}
}