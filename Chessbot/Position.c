#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include "c_array.h"

const int directions[8] = {
	8, -8, -1, 1, 7, -7, 9, -9
};


U64 precomputed_knight_moves[64];

U64 piece_attacks[6][64];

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


char num_squares_to_edge[64][8];
char knight_control_map[64];

U64 LineBB[64][64];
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


void AddMove(Moves* moves, U16 move) {
	moves->moves[moves->count] = move;
	moves->count++;
}

void RemoveMove(Moves* moves, int index) {
	moves->moves[index] = moves->moves[moves->count-1];
	moves->count--;
}

void SwapMove(Moves* moves, int index1, int index2) {
	U16 temp = moves->moves[index1];
	moves->moves[index1] = moves->moves[index2];
	moves->moves[index2] = temp;
}

void DebugMoves(Moves moves) {
	for (int i = 0; i < moves.count; i++) {
		printf("%d to %d\n", from_sqr(moves.moves[i]), to_sqr(moves.moves[i]));
	}
	printf("Legal moves: %d\n", moves.count);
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
			piece_attacks[KNIGHT][sqr] = knight_moves;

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
			
			// Rook
			piece_attacks[ROOK][sqr] = (Rank1BB << rank) ^ (FileABB << file);
		}
	}

	// Init between bitboards and line bitboards
	for (int sq1 = 0; sq1 < 64; sq1++) {
		for (int sq2 = 0; sq2 < 64; sq2++) {
			BetweenBB[sq1][sq2] = 0ULL;
			LineBB[sq1][sq2] = 0ULL;
			if (!aligned(sq1, sq2)) {
				continue;
			}
			PieceType pt;
			if (sq1 % 8 == sq2 % 8 || sq1 / 8 == sq2 / 8) {
				pt = ROOK;
			} else {
				pt = BISHOP;
			}
			U64 AttackBB = attacks_bb(pt, sq1, square_bb(sq2)) & attacks_bb(pt, sq2, square_bb(sq1));
			U64 line_bb = (attacks_bb(pt, sq1, 0ULL) & attacks_bb(pt, sq2, 0ULL));
			line_bb |= square_bb(sq1) | square_bb(sq2);
			LineBB[sq1][sq2] = line_bb;
			BetweenBB[sq1][sq2] = AttackBB;
			BetweenBB[sq1][sq2] |= square_bb(sq2);
		}
	}
	//U64 test = attacks_bb(ROOK, sq1, square_bb(sq2)) & attacks_bb(ROOK, sq2, square_bb(sq1));
	//DebugOutputBB(test);
}


void DebugOutputPosition(Position *pos) {
	for (int sq = a8; sq <= h1; sq++) {
		PieceType pt = PositionGetPiece(pos, sq);
		char c;
		switch (pt) {
		case ROOK:
			c = 'R';
			break;
		case BISHOP:
			c = 'B';
			break;
		case QUEEN:
			c = 'Q';
			break;
		case KNIGHT:
			c = 'N';
			break;
		case KING:
			c = 'K';
			break;
		case PAWN:
			c = 'P';
			break;
		default:
			c = '.';
		}
		if (pos->colorBB[BLACK] & (square_bb(sq))) {
			c = tolower(c);
		}
		printf("%c", c);
		if (square_bb(sq) & FileHBB) {
			printf("\n");
		}
	}
	printf("\n");
}



static inline void RecalculateTotalBitmasks(Position* pos) {
	pos->pieceBB[PAWN] = pos->whitePawns | pos->blackPawns;
	pos->pieceBB[KNIGHT] = pos->whiteKnights | pos->blackKnights;
	pos->pieceBB[BISHOP] = pos->whiteBishops | pos->blackBishops;
	pos->pieceBB[ROOK] = pos->whiteRooks | pos->blackRooks;
	pos->pieceBB[QUEEN] = pos->whiteQueens | pos->blackQueens;
	pos->pieceBB[KING] = pos->whiteKing | pos->blackKing;


	pos->colorBB[WHITE] = pos->whitePawns | pos->whiteBishops | pos->whiteKing | pos->whiteKnights | pos->whiteQueens | pos->whiteRooks;
	pos->colorBB[BLACK] = pos->blackPawns | pos->blackBishops | pos->blackKing | pos->blackKnights | pos->blackQueens | pos->blackRooks;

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

	pos->halfmove_clock = 0;
	pos->fullmove_counter = 0;
	
	pos->king_squares[0] = 0;
	pos->king_squares[1] = 0;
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

			between &= pos->pieceBB[ANY];
			between &= ~(king_bb);
			between &= att_bb;
			if (between & pos->colorBB[!color]) {
				continue;
			}

			// we now have all the pieces between the sniper and the king. If there is exactly ONE piece
			// of our same color, the king will be in check if it moves, so we add it to our bitboard of blockers.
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
	
	if (special_type != EN_PASSANT) {
		pos->en_passant_square = 0;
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
			pos->king_squares[WHITE] = to;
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
				if (special_type == EN_PASSANT) {
					int capture_square = to + 8;
					pop_bit(pos->blackPawns, capture_square);
				} else if ((from - to) == 16) {
					pos->en_passant_square = from - 8;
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
			} else if (from == pos->king_squares[WHITE]) {
				pop_bit(pos->whiteKing, from);
				set_bit(pos->whiteKing, to);
				pos->king_squares[WHITE] = to;
				pos->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
			}
		}

		// capture black piece
		if (get_bit(pos->colorBB[BLACK], to)) {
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
		}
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
			pos->king_squares[BLACK] = to;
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
				if (special_type == EN_PASSANT) {
					int capture_square = to - 8;
					pop_bit(pos->whitePawns, capture_square);
				} else if ((to - from) == 16) {
					pos->en_passant_square = from + 8;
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
			else if (from == pos->king_squares[BLACK]) {
				pop_bit(pos->blackKing, from);
				set_bit(pos->blackKing, to);
				pos->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
				pos->king_squares[BLACK] = to;
			}
		}
		// capture white piece
		if (get_bit(pos->colorBB[WHITE], to)) {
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
		}
	}
	
	if (pos->turn == WHITE) {
		pos->turn = BLACK;
	}
	else {
		pos->turn = WHITE;
	}


	pos->second_last_move = pos->last_move;
	pos->last_move = move;
	RecalculateTotalBitmasks(pos);
	RecalculateBlockers(pos, pos->turn);
	pos->is_check = PositionIsCheck(pos, pos->turn);
}


U64 attacks_bb(PieceType pt, int square, U64 occupied) {
	U64 res = 0ULL;
	switch (pt) {
	case ROOK:
		// do attacks include the occupied square itself..?
		for (int direction_ind = 0; direction_ind < 4; direction_ind++) {
			// loop to end of board
			int dist = num_squares_to_edge[square][direction_ind];
			for (int offset = 0; offset < dist; offset++) {
				int target_square = square + directions[direction_ind] * (offset + 1);

				set_bit(res, target_square);
				
				if (occupied & square_bb(target_square)) {
					break;
				}

			}
		}
		return res;
	case BISHOP:
		// do attacks inclide the occupied square itself..?
		for (int direction_ind = 4; direction_ind < 8; direction_ind++) {
			// loop to end of board
			int dist = num_squares_to_edge[square][direction_ind];
			for (int offset = 0; offset < dist; offset++) {
				int target_square = square + directions[direction_ind] * (offset + 1);

				set_bit(res, target_square);
				
				if (occupied & square_bb(target_square)) {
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


static PieceType ascii_to_piece(char c) {
	c = toupper(c);
	switch (c) {
	case 'P':
		return PAWN;
	case 'R':
		return ROOK;
	case 'K':
		return KING;
	case 'N':
		return KNIGHT;
	case 'B':
		return BISHOP;
	case 'Q':
		return QUEEN;
	default:
		return ANY;
	}
}


static void PositionPutPiece(Position* pos, PieceType pt, Color color, U16 sqr) {
	set_bit(pos->pieceBB[pt], sqr);
	set_bit(pos->colorBB[color], sqr);
	set_bit(pos->pieceBB[ANY], sqr);
	U64* bb = NULL;
	if (pt == PAWN) {
		bb = color == WHITE ? &pos->whitePawns : &pos->blackPawns;
	} else if (pt == ROOK) {
		bb = color == WHITE ? &pos->whiteRooks : &pos->blackRooks;
	} else if (pt == BISHOP) {
		bb = color == WHITE ? &pos->whiteBishops : &pos->blackBishops;
	} else if (pt == QUEEN) {
		bb = color == WHITE ? &pos->whiteQueens : &pos->blackQueens;
	} else if (pt == KING) {
		bb = color == WHITE ? &pos->whiteKing : &pos->blackKing;
	} else if (pt == KNIGHT) {
		bb = color == WHITE ? &pos->whiteKnights : &pos->blackKnights;
	} else {
		bb = pos->colorBB[color];
	}
	set_bit(*bb, sqr);
}

void PositionLoadFen(Position *pos, char* fen, int len) {
	PositionInit(pos);
	U16 sqr = a8;
	int str_ind = 0;
	// first parse board state
	while (sqr <= h1) {
		char val = fen[str_ind];
		str_ind++;
		if (val == '/') {
			continue;
		} if (isdigit(val)) {
			sqr += (int)(val - '0');
			continue;
		}
		// uppercase is white lowercase is black
		Color color;
		if (isupper(val)) {
			color = WHITE;
		} else {
			color = BLACK;
		}
		PieceType pt = ascii_to_piece(val);
		PositionPutPiece(pos, pt, color, sqr);
		if (pt == KING) {
			if (color == WHITE) {
				pos->king_squares[WHITE] = sqr;
			} else {
				pos->king_squares[BLACK] = sqr;
			}
		}
		sqr++;
	}
	str_ind++;
	Color turn = fen[str_ind] == 'w' ? WHITE : BLACK;
	str_ind += 2;
	pos->turn = turn;
	// castling rights
	int castling_rights = 0;
	if (fen[str_ind] == '-') {
		str_ind+=2;
	} else {
		while (fen[str_ind] != ' ') {
			if (fen[str_ind] == 'K') {
				castling_rights |= WHITE_CASTLE_KINGSIDE;
			} else if (fen[str_ind] == 'Q') {
				castling_rights |= WHITE_CASTLE_QUEENSIDE;
			} else if (fen[str_ind] == 'k') {
				castling_rights |= BLACK_CASTLE_KINGSIDE;
			} else if (fen[str_ind] == 'q') {
				castling_rights |= BLACK_CASTLE_QUEENSIDE;
			}
			str_ind++;
		}
		str_ind++;
	}
	pos->castling_rights = castling_rights;
	// en passant square
	int en_passant_square = 0;
	if (fen[str_ind] == '-') {
		str_ind++;
	} else {
		int col = fen[str_ind] - 'a';
		int row = -(fen[str_ind+1] - '8');
		en_passant_square = row * 8 + col;
		str_ind += 2;
	}
	pos->en_passant_square = en_passant_square;
	U16 halfmove_clock = 0;
	U16 fullmove_counter = 0;
	// half move clock
	if (fen[str_ind] != ' ') {
		goto fin;
	}
	str_ind++;
	while (fen[str_ind] != ' ' && fen[str_ind] != '\n' && fen[str_ind] != '\0') {
		halfmove_clock *= 10;
		halfmove_clock += fen[str_ind] - '0';
		str_ind++;
	}
	// full move counter
	while (fen[str_ind] != '\0' && fen[str_ind] != '\n' && fen[str_ind] != ' ') {
		fullmove_counter *= 10;
		fullmove_counter += fen[str_ind] - '0';
		str_ind++;
	}

	goto fin;
fin:
	pos->halfmove_clock = halfmove_clock;
	pos->fullmove_counter = fullmove_counter;
	RecalculateTotalBitmasks(pos);
	RecalculateBlockers(pos, pos->turn);
	RecalculateBlockers(pos, !pos->turn);
	pos->is_check = PositionIsCheck(pos, pos->turn);
}


Moves PositionGenerateMoves(Position* position, Color turn) {
	Moves moves;
	moves.count = 0;
	
	GenerateKingMoves(position, turn, &moves);

	// only generate king moves for double check
	if (position->is_check == 2) {
		return moves;
	}

	// rooks
	U64 rooks = position->pieceBB[ROOK] & position->colorBB[turn];
	while (rooks) {
		int piece_pos = pop_lsb(&rooks);
		GenerateSlidingMoves(position, piece_pos, turn, &moves, 1, 0);
	}
	// queens
	U64 queens = position->pieceBB[QUEEN] & position->colorBB[turn];
	while (queens) {
		int piece_pos = pop_lsb(&queens);
		GenerateSlidingMoves(position, piece_pos, turn, &moves, 1, 1);
	}
	// bishops
	U64 bishops = position->pieceBB[BISHOP] & position->colorBB[turn];
	while (bishops) {
		int piece_pos = pop_lsb(&bishops);
		GenerateSlidingMoves(position, piece_pos, turn, &moves, 0, 1);
	}
	// Knights.... ugh
	U64 knights = position->pieceBB[KNIGHT] & position->colorBB[turn];
	while (knights) {
		int piece_pos = pop_lsb(&knights);
		GenerateKnightMoves(position, piece_pos, turn, &moves);
	}
	U64 pawns = position->pieceBB[PAWN] & position->colorBB[turn];
	while (pawns) {
		int piece_pos = pop_lsb(&pawns);
		GeneratePawnMoves(position, piece_pos, turn, &moves);
	}

	return moves;
}


inline int friendly_piece_on_square(Position* position, int target_square, Color turn) {
	if (position->colorBB[turn] & square_bb(target_square)) {
		return 1;
	}
	return 0;
//	return position->colorBB[turn] & square_bb(target_square);
}

inline int enemy_piece_on_square(Position* position, int target_square, Color turn) {
	return friendly_piece_on_square(position, target_square, turn == WHITE ? BLACK : WHITE);
}


void GenerateSlidingMoves(Position *position, int piece_pos, Color turn, Moves *moves, char gen_straight_moves, char gen_diag_moves) {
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
			AddMove(moves, move);
			
			if (enemy_piece_on_square(position, target_square, turn)) {
				break;
			}
		}
	}
}


void GenerateKnightMoves(Position* position, int piece_pos, Color turn, Moves* moves) {
	U64 attacks = precomputed_knight_moves[piece_pos];
	while (attacks) {
		int target_square = pop_lsb(&attacks);
		if (friendly_piece_on_square(position, target_square, turn)) {
			continue;
		}
		U16 move = CreateMove(piece_pos, target_square);
		AddMove(moves, move);
	}
}


static inline void GenerateAndAppendPawnPromotions(U16 move, Moves* moves) {
	move |= PROMOTION;
	U16 queen_promotion = move | PROMOTE_QUEEN;
	U16 knight_promotion = move | PROMOTE_KNIGHT;
	U16 bishop_promotion = move | PROMOTE_BISHOP;
	U16 rook_promotion = move | PROMOTE_ROOK;
	AddMove(moves, queen_promotion);
	AddMove(moves, knight_promotion);
	AddMove(moves, bishop_promotion);
	AddMove(moves, rook_promotion);
}


void GeneratePawnMoves(Position* position, int piece_pos, Color turn, Moves* moves) {
	U64 all_pieces_bb = position->pieceBB[ANY];
	U16 move;
	if (turn == WHITE) {
		if (!get_bit(all_pieces_bb, piece_pos - 8)) {
			move = CreateMove(piece_pos, piece_pos - 8);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				AddMove(moves, move);
				if (piece_pos / 8 == 6 && get_bit(all_pieces_bb, piece_pos - 16) == 0) {
					// double pawn push
					move = CreateMove(piece_pos, piece_pos - 16);
					AddMove(moves, move);
				}
			}
		} if (piece_pos % 8 != 0 && (get_bit(position->colorBB[BLACK], piece_pos - 9) || piece_pos - 9 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos - 9);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos - 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->colorBB[BLACK], piece_pos - 7) || piece_pos - 7 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos - 7);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos - 7 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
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
				AddMove(moves, move);
				if (get_bit(all_pieces_bb, piece_pos + 16) == 0 && piece_pos / 8 == 1) {
					move = CreateMove(piece_pos, piece_pos + 16);
					AddMove(moves, move);
				}
			}
		} if (piece_pos % 8 != 0 && (get_bit(position->colorBB[WHITE], piece_pos + 7) || piece_pos + 7 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos + 7);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos + 7 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->colorBB[WHITE], piece_pos + 9) || piece_pos + 9 == position->en_passant_square)) {
			move = CreateMove(piece_pos, piece_pos + 9);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (piece_pos + 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		}
	}
}

void GenerateKingMoves(Position* position, Color turn, Moves* moves) {
	U16 move;
	char piece_pos = position->king_squares[turn];

	int target_square;
	if ((piece_pos + 1) % 8 != 0) {
		target_square = piece_pos + 1;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			AddMove(moves, move);
		}
		if (piece_pos + 9 < 64) {
			target_square = piece_pos + 9;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				AddMove(moves, move);
			}
		}
	} if (piece_pos + 8 < 64) {
		target_square = piece_pos + 8;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			AddMove(moves, move);
		}
		if (piece_pos % 8 != 0) {
			target_square = piece_pos + 7;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				AddMove(moves, move);
			}
		}
	} if (piece_pos % 8 != 0) {
		target_square = piece_pos - 1;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			AddMove(moves, move);
		}
		if (piece_pos - 9 > 0) {
			target_square = piece_pos - 9;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				AddMove(moves, move);
			}
		}
	} if (piece_pos - 8 > 0) {
		target_square = piece_pos - 8;
		if (!friendly_piece_on_square(position, target_square, turn)) {
			move = CreateMove(piece_pos, target_square);
			AddMove(moves, move);
		}
		if (piece_pos % 8 != 7) {
			target_square = piece_pos - 7;
			if (!friendly_piece_on_square(position, target_square, turn)) {
				move = CreateMove(piece_pos, target_square);
				AddMove(moves, move);
			}
		}
	}
	// castling
	
	// kingside
	const int KINGSIDE_RIGHTS  = turn == WHITE ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	const int QUEENSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	U64 all_pieces = position->pieceBB[ANY];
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
			AddMove(moves, move);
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
			AddMove(moves, move);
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


// Returns number of pieces attacking king
int PositionIsCheck(Position* position, Color turn) {
	U64 square_attackers = attackers_to(position, position->king_squares[turn], position->pieceBB[ANY]);
	square_attackers &= position->colorBB[!turn];

	if (square_attackers == 0) {
		return 0;
	}
	if (more_than_one(square_attackers)) {
		return 2;
	}
	return 1;
}


U64 attackers_to(Position *position, int target, U64 occupied) {
	U64 res = 0ULL;
	res |= PawnControlBB[WHITE][target] & Pieces(position, PAWN, WHITE);
	res |= PawnControlBB[BLACK][target] & Pieces(position, PAWN, BLACK);
	res |= precomputed_knight_moves[target] & position->pieceBB[KNIGHT];
	res |= attacks_bb(ROOK, target, occupied) & (position->pieceBB[ROOK] | position->pieceBB[QUEEN]);
	res |= attacks_bb(BISHOP, target, occupied) & (position->pieceBB[BISHOP] | position->pieceBB[QUEEN]);
	// add king attacks next
	res |= GenKingAttacksBB(square_bb(target)) & position->pieceBB[KING];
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
	// double check
	if (position->is_check == 2 && PositionGetPiece(position, from_sqr(move)) != KING) {
		return 0;
	}
	// En passant is legal if king is not attacked after move is made (rare case so this is ok)
	if (get_special_type(move) == EN_PASSANT) {
		Position cp;
		memcpy(&cp, position, sizeof(Position));
		PositionMakeMove(&cp, move);
		int is_check = PositionIsCheck(&cp, position->turn);
		if (is_check) {
			//DebugOutputPosition(&cp);
			return 0;
		}
		return 1;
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
		U64 all_pieces = position->pieceBB[ANY];
		attacks |= attackers_to(position, from_sqr(move), all_pieces);
		attacks |= attackers_to(position, sqr1, all_pieces);
		attacks |= attackers_to(position, sqr2, all_pieces);
		attacks &= Pieces(position, ANY, position->turn ^ 1);
		return attacks == 0;
	}
	// king move is legal if the destination square is undefended
	int king_square = position->king_squares[position->turn];

	if (from_sqr(move) == king_square) {

		U64 square_attackers = attackers_to(position, to_sqr(move), position->pieceBB[ANY] ^ square_bb(from_sqr(move)));
		square_attackers &= position->colorBB[!position->turn];
		return square_attackers == 0;
	}

	// Code here is for normal pieces
	// First see if king is in check. If they are, you can only make moves to capture pieces or block the check
	if (position->is_check) {
		U64 king_attackers = attackers_to(position, king_square, (position->pieceBB[ANY])) & position->colorBB[!position->turn];
		int check_giver = lsb(king_attackers);
		// need to either be between check or capture the attacker
		if (to_sqr(move) != check_giver && !(square_bb(to_sqr(move)) & BetweenBB[king_square][check_giver])) {
			return 0;
		}
	}

	
	// piece is pinned. final test for it to be legal is whether or not it's moving along the axis of the king
	// PS: Need logic for blocking checks with pieces!
	U64 pinned_pieces = position->blockers_for_king[position->turn];
	if (!(pinned_pieces & square_bb(from_sqr(move)))) {
		return 1;
	}

	U64 line = LineBB[from_sqr(move)][king_square];
	//DebugOutputBB(square_bb(to_sqr(move)) | square_bb(from_sqr(move) | square_bb(king_square)));
	//DebugOutputBB(comp_line);
	//DebugOutputBB(line);
	U64 dest_bb = square_bb(to_sqr(move));
	if (line & dest_bb) {
		return 1;
	}
	return 0;
}


void PositionRemoveIllegalMoves(Position* position, Moves* moves) {

	for (int i = 0; i < moves->count; i++) {
		// this should probably be outer loop
		if (!Legal(position, moves->moves[i])) {
			RemoveMove(moves, i);
			i--;
		}
		continue;
	}
}