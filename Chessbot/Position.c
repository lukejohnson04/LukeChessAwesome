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

U64 BetweenBB[64][64];
U64 PawnControlBB[2][64];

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


int aligned(U16 sq1, U16 sq2) {
	if (sq1 % 8 == sq2 % 8) {
		return 1;
	} if (sq1 / 8 == sq2 / 8) {
		return 1;
	}
	// make this much actually work this is awful
	// this is supposed to check if they are on the same diagonal
	int rank1 = sq1 / 8;
	int file1 = sq1 % 8;
	int rank2 = sq2 / 8;
	int file2 = sq2 % 8;

	// downright and upright
	if (file2 > file1) {
		if (rank2 < rank1) {
			if ((rank1 - rank2) == file2 - file1) {
				return 1;
			}
		} else {
			if ((rank2 - rank1) == file2 - file1) {
				return 1;
			}
		}
	// upleft and downleft
	} else {
		if (rank2 < rank1) {
			if ((rank1 - rank2) == file1 - file2) {
				return 1;
			}
		}
		else {
			if ((rank2 - rank1) == file1 - file2) {
				return 1;
			}
		}
	}
	
	return 0;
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

			// generate which squares a pawn can be on to control this square

			U64 white_control = 0ULL;
			U64 black_control = 0ULL;
			if (rank < 6) {
				if (file < 7) {
					set_bit(white_control, sqr + 9);
				} if (file > 0) {
					set_bit(white_control, sqr + 7);
				}
			} if (rank > 1) {
				if (file < 7) {
					set_bit(black_control, sqr - 7);
				} if (file > 0) {
					set_bit(black_control, sqr - 9);
				}
			}
			PawnControlBB[WHITE][sqr] = white_control;
			PawnControlBB[BLACK][sqr] = black_control;
		}
	}

	// Init between bitboards
	for (int sq1 = 0; sq1 < 64; sq1++) {
		for (int sq2 = 0; sq2 < 64; sq2++) {
			BetweenBB[sq1][sq2] = 0ULL;
			if (!aligned(sq1, sq2)) {
				continue;
			}
			U64 AttackBB;
			if (sq1 % 8 == sq2 % 8 || sq1 / 8 == sq2 / 8) {
				AttackBB = attacks_bb(ROOK, sq1, square_bb(sq2)) & attacks_bb(ROOK, sq2, square_bb(sq1));
			} else {
				AttackBB = attacks_bb(BISHOP, sq1, square_bb(sq2)) & attacks_bb(BISHOP, sq2, square_bb(sq1));
			}
			BetweenBB[sq1][sq2] = AttackBB;
			BetweenBB[sq1][sq2] |= square_bb(sq2);
		}
	}
	//U64 test = attacks_bb(ROOK, sq1, square_bb(sq2)) & attacks_bb(ROOK, sq2, square_bb(sq1));
	//DebugOutputBB(test);
}


static inline void RecalculateTotalBitmasks(Position* pos) {
	pos->black_all = pos->blackPawns | pos->blackBishops | pos->blackKing | pos->blackKnights | pos->blackQueens | pos->blackRooks;
	pos->white_all = pos->whitePawns | pos->whiteBishops | pos->whiteKing | pos->whiteKnights | pos->whiteQueens | pos->whiteRooks;

	pos->pieceBB[PAWN] = pos->whitePawns | pos->blackPawns;
	pos->pieceBB[KNIGHT] = pos->whiteKnights | pos->blackKnights;
	pos->pieceBB[BISHOP] = pos->whiteBishops | pos->blackBishops;
	pos->pieceBB[ROOK] = pos->whiteRooks | pos->blackRooks;
	pos->pieceBB[QUEEN] = pos->whiteQueens | pos->blackQueens;
	pos->pieceBB[KING] = pos->whiteKing | pos->blackKing;

	pos->colorBB[WHITE] = pos->white_all;
	pos->colorBB[BLACK] = pos->black_all;

	pos->pieceBB[ANY] = pos->colorBB[WHITE] | pos->colorBB[BLACK];

	pos->blockers_for_king[WHITE] = 0ULL;
	pos->blockers_for_king[BLACK] = 0ULL;
}




void PositionInit(Position* pos) {
	memset(pos->pieceBB, 0ULL, sizeof(U64) * 7);
	memset(pos->colorBB, 0ULL, sizeof(U64) * 2);
	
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
	pos->turn = WHITE;
	pos->is_check = 0;
	pos->castled = 0;
}


U16 CreateMove(U16 from, U16 to) {
	U16 res = to;
	res <<= 6;
	res |= from;
	return res;
}



void RecalculateBlockers(Position* pos, Color color) {
	U64 blockers = 0ULL;
	U64 king_bb = color == WHITE ? pos->whiteKing : pos->blackKing;// Pieces(pos, KING, color);
	U16 king_pos = lsb(king_bb);

	U64 piece_bbs[3];
	piece_bbs[0] = Pieces(pos, ROOK, color == WHITE ? BLACK : WHITE);
	piece_bbs[1] = Pieces(pos, BISHOP, color == WHITE ? BLACK : WHITE);
	piece_bbs[2] = Pieces(pos, QUEEN, color == WHITE ? BLACK : WHITE);

	
	for (int i = 0; i < 3; i++) {
		U64 pieces = piece_bbs[i];
		while (pieces) {
			int sqr = pop_lsb(&pieces);
			PieceType type = i == 0 ? ROOK : i == 1 ? BISHOP : QUEEN;

			U64 between = BetweenBB[sqr][king_pos];
			U64 att_bb = attacks_bb(type, sqr, 0ULL);

			between &= pos->colorBB[color];
			between &= ~(king_bb);

			// we now have all the pieces between the sniper and the king. If there is exactly ONE piece
			// of our same color, the king will be in check if it moves, so we add it to our bitboard of blockers.
			between &= att_bb;
			if (between) {
				if (!more_than_one(between)) {
					set_bit(blockers, lsb(between));
				}
			}
		}
	}
	pos->blockers_for_king[color] = blockers;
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
	
	if (pos->turn == WHITE) {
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
	
	if (pos->turn == WHITE) {
		pos->turn = BLACK;
	}
	else {
		pos->turn = WHITE;
	}

	pos->is_check = PositionIsCheck(pos, pos->turn);

	pos->second_last_move = pos->last_move;
	pos->last_move = move;
}


U64 attacks_bb(PieceType pt, int square, U64 occupied) {
	U64 res = 0ULL;
	switch (pt) {
	case ROOK:
		// do attacks inclide the occupied square itself..?
		for (int direction_ind = 0; direction_ind < 4; direction_ind++) {
			// loop to end of board
			for (int offset = 0; offset < num_squares_to_edge[square][direction_ind]; offset++) {
				int target_square = square + directions[direction_ind] * (offset + 1);

				set_bit(res, target_square);
				
				if (occupied & (1ULL << target_square)) {
					break;
				}

			}
		}
		return res;
	case BISHOP:
		// do attacks inclide the occupied square itself..?
		for (int direction_ind = 4; direction_ind < 8; direction_ind++) {
			// loop to end of board
			for (int offset = 0; offset < num_squares_to_edge[square][direction_ind]; offset++) {
				int target_square = square + directions[direction_ind] * (offset + 1);

				set_bit(res, target_square);
				
				if (occupied & (1ULL << target_square)) {
					break;
				}
			}
		}
		return res;
	case QUEEN:
		return attacks_bb(ROOK, square, occupied) | attacks_bb(BISHOP, square, occupied);
	case KNIGHT:
		return precomputed_knight_moves[square];
	case PAWN:
		return res;
	case KING:
		return res;
	}
	return res;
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

	pos->turn = WHITE;
	pos->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;
	pos->en_passant_square = 0;
	pos->castled = 0;
	pos->is_check = 0;
	pos->last_move = 0;
	pos->second_last_move = 0;

	RecalculateTotalBitmasks(pos);
}



CArray *PositionGenerateMoves(Position* position, Color turn) {
	CArray *moves = malloc(sizeof(CArray));
	CArray_init(moves, sizeof(U16));
	// rooks
	U64 rooks = turn == WHITE ? position->whiteRooks : position->blackRooks;
	while (rooks) {
		int piece_pos = pop_lsb(&rooks);
		GenerateSlidingMoves(position, piece_pos, turn, moves, 1, 0);
	}
	// queens
	U64 queens = turn == WHITE ? position->whiteQueens : position->blackQueens;
	while (queens) {
		int piece_pos = pop_lsb(&queens);
		GenerateSlidingMoves(position, piece_pos, turn, moves, 1, 1);
	}
	// bishops
	U64 bishops = turn == WHITE ? position->whiteBishops : position->blackBishops;
	while (bishops) {
		int piece_pos = pop_lsb(&bishops);
		GenerateSlidingMoves(position, piece_pos, turn, moves, 0, 1);
	}
	// Knights.... ugh
	U64 knights = turn == WHITE ? position->whiteKnights : position->blackKnights;
	while (knights) {
		int piece_pos = pop_lsb(&knights);
		GenerateKnightMoves(position, piece_pos, turn, moves);
	}
	U64 pawns = turn == WHITE ? position->whitePawns : position->blackPawns;
	while (pawns) {
		int piece_pos = pop_lsb(&pawns);
		GeneratePawnMoves(position, piece_pos, turn, moves);
	}
	U64 king_bb = turn == WHITE ? position->whiteKing : position->blackKing;
	GenerateKingMoves(position, king_bb, turn, moves);

	return moves;
}


inline int friendly_piece_on_square(Position* position, int target_square, Color turn) {
	if ((turn == WHITE && get_bit(position->white_all, target_square)) ||
		(turn == BLACK && get_bit(position->black_all, target_square))) {
		return 1;
	}
	return 0;
}

inline int enemy_piece_on_square(Position* position, int target_square, Color turn) {
	return friendly_piece_on_square(position, target_square, turn == WHITE ? BLACK : WHITE);
}


void GenerateSlidingMoves(Position *position, int piece_pos, Color turn, CArray *moves, char gen_straight_moves, char gen_diag_moves) {
	// first four directions
	int start_ind = gen_straight_moves ? 0 : 4;
	int end_ind = gen_diag_moves ? 8 : 4;

	for (int direction_ind = start_ind; direction_ind < end_ind; direction_ind++) {
		// loop to end of board
		for (int offset = 0; offset < num_squares_to_edge[piece_pos][direction_ind]; offset++) {
			int target_square = piece_pos + directions[direction_ind] * (offset+1);

			// Check if theres a piece of your own color
			if (friendly_piece_on_square(position, target_square, turn)) {
				break;
			}

			// add square
			U16 move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
			
			if (enemy_piece_on_square(position, target_square, turn)) {
				break;
			}
		}
	}
}


void GenerateKnightMoves(Position* position, int piece_pos, Color turn, CArray* moves) {
	U64 attacks = precomputed_knight_moves[piece_pos];
	while (attacks) {
		int target_square = pop_lsb(&attacks);
		if (friendly_piece_on_square(position, target_square, turn)) {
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


void GeneratePawnMoves(Position* position, int piece_pos, Color turn, CArray* moves) {
	U64 all_pieces_bb = position->white_all | position->black_all;
	U16 move;
	if (turn == WHITE) {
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

void GenerateKingMoves(Position* position, U64 king_bb, Color turn, CArray* moves) {
	U16 move;
	char piece_pos = lsb(king_bb);

	int target_square;
	if ((piece_pos + 1) % 8 != 0) {
		target_square = piece_pos + 1;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos + 9 < 64) {
			target_square = piece_pos + 9;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos + 8 < 64) {
		target_square = piece_pos + 8;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos % 8 != 0) {
			target_square = piece_pos + 7;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos % 8 != 0) {
		target_square = piece_pos - 1;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos - 9 > 0) {
			target_square = piece_pos - 9;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	} if (piece_pos - 8 > 0) {
		target_square = piece_pos - 8;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			CArray_push_back(moves, &move);
		}
		if (piece_pos % 8 != 7) {
			target_square = piece_pos - 7;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				CArray_push_back(moves, &move);
			}
		}
	}
	// castling
	
	// kingside
	const int KINGSIDE_RIGHTS  = turn == WHITE ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	const int QUEENSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	U64 all_pieces = position->white_all | position->black_all;
	if (position->castling_rights & KINGSIDE_RIGHTS) {
		int kingside_g_square;
		int kingside_f_square;
		if (turn == WHITE) {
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
			move = CreateMove(turn == WHITE ? e1 : e8, kingside_g_square);
			move |= CASTLING;
			CArray_push_back(moves, &move);
		}
	}
	if (position->castling_rights & QUEENSIDE_RIGHTS) {
		int queenside_b_square;
		int queenside_c_square;
		int queenside_d_square;
		if (turn == WHITE) {
			queenside_b_square = b1;
			queenside_c_square = c1;
			queenside_d_square = d1;
		} else {
			queenside_b_square = b8;
			queenside_c_square = c8;
			queenside_d_square = d8;
		}
		if ((all_pieces & square_bb(queenside_c_square)) == 0 &&
			(all_pieces & square_bb(queenside_d_square)) == 0 &&
			(all_pieces & square_bb(queenside_b_square)) == 0) {
			move = CreateMove(turn == WHITE ? e1 : e8, queenside_c_square);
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


static int CheckResponsesForKingCapture(Position* position, U16 king_sqr, Color turn) {
	// Yikes... heres where i need the make move unmake move shit
	CArray *responses = PositionGenerateMoves(position, turn);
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


// Returns number of pieces attacking king
int PositionIsCheck(Position* position, Color turn) {
	U64 king_bb = position->pieceBB[KING] & position->colorBB[turn];
	U64 square_attackers = attackers_to(position, lsb(king_bb), position->white_all | position->black_all);
	square_attackers &= position->colorBB[!turn];

	if (more_than_one(square_attackers)) {
		return 2;
	}
	return square_attackers != 0;
}


U64 attackers_to(Position *position, int target, U64 occupied) {
	U64 res = 0ULL;
	res |= PawnControlBB[WHITE][target] & Pieces(position, PAWN, WHITE);
	res |= PawnControlBB[BLACK][target] & Pieces(position, PAWN, BLACK);
	res |= precomputed_knight_moves[target] & position->pieceBB[KNIGHT];
	res |= attacks_bb(ROOK, target, occupied) & (position->whiteRooks | position->blackRooks | position->whiteQueens | position->blackQueens);
	res |= attacks_bb(BISHOP, target, occupied) & (position->whiteBishops | position->blackBishops | position->whiteQueens | position->blackQueens);
	res |= attacks_bb(KNIGHT, target, occupied) & (position->whiteKnights | position->blackKnights);
	// add king attacks next
	return res;
}


U64 Pieces(Position *position, PieceType pt, Color color) {
	return position->pieceBB[pt] & position->colorBB[color];
}


int does_piece_attack_square(Position* position, PieceType pt, int piece_pos, int target) {
	return square_bb(target) & attacks_bb(pt, piece_pos, position->pieceBB[ANY]);
}

int does_piece_attack_bb(Position* position, PieceType pt, int piece_pos, U64 target) {
	return target & attacks_bb(pt, piece_pos, position->pieceBB[ANY]);
}


// Just king moves and regular piece moves for now
static int Legal(Position* position, U16 move) {
	int king_square = lsb(Pieces(position, KING, position->turn));

	// En passant is legal if king is not attacked after move is made (rare case so this is ok)
	if (get_special_type(move) == EN_PASSANT) {
		// idfk bro LMAO
	}
	
	if (get_special_type(move) == CASTLING) {
		U64 attacks = 0ULL;
		int sqr1, sqr2;
		if (to_sqr(move) > from_sqr(move)) {
			sqr1 = from_sqr(move) + 1;
			sqr2 = from_sqr(move) + 2;
		}
		else {
			sqr1 = from_sqr(move) - 1;
			sqr2 = from_sqr(move) - 2;
		}
		U64 all_pieces = position->white_all | position->black_all;
		attacks |= attackers_to(position, from_sqr(move), all_pieces);
		attacks |= attackers_to(position, sqr1, all_pieces);
		attacks |= attackers_to(position, sqr2, all_pieces);
		attacks &= Pieces(position, ANY, position->turn ^ 1);
		return attacks == 0;
	}
	// king move is legal if the destination square is undefended
	if (from_sqr(move) == king_square) {

		U64 square_attackers = attackers_to(position, to_sqr(move), (position->white_all | position->black_all) ^ square_bb(from_sqr(move)));
		square_attackers &= position->colorBB[position->turn == WHITE ? BLACK : WHITE];
		return square_attackers == 0;
	}

	// Code here is for normal pieces
	// First see if king is in check. If they are, you can only make moves to capture pieces or block the check
	if (position->is_check) {
		U64 king_attackers = attackers_to(position, king_square, (position->pieceBB[ANY])) & position->colorBB[!position->turn];
		if (more_than_one(king_attackers)) {
			return 0;
		}
		int pos = lsb(king_attackers);
		if (to_sqr(move) != pos && !(square_bb(to_sqr(move)) & BetweenBB[pos][king_square])) {
			return 0;
		}
	}

	// PS: Need logic for blocking checks with pieces!
	
	if (!(position->blockers_for_king[position->turn] & square_bb(from_sqr(move))) ||
		(aligned(from_sqr(move),to_sqr(move)) && aligned(from_sqr(move), king_square) && aligned(to_sqr(move),king_square))) {
		return 1;
	}
	return 0;
}


void PositionRemoveIllegalMoves(Position* position, CArray* moves) {

	for (int i = 0; i < moves->size; i++) {
		// this should probably be outer loop
		U16 move = *(U16*)CArray_get(moves, i);

		if (!Legal(position, move)) {
			CArray_remove(moves, i);
			i--;
		}
		continue;
	}
}