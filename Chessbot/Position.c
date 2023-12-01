#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <inttypes.h>

#include "c_array.h"
#include "Magic.h"
#include "Zoborist.h"

const int directions[8] = {
	8, -8, -1, 1, 7, -7, 9, -9
};


U64 precomputed_knight_moves[64];

U64 piece_attacks[7][64];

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


const char startpos_fen[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";




void GenerateCastlingMoves(Position* position, Color turn, Moves* moves);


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


void DebugMoves(Moves moves) {
	for (int i = 0; i < moves.count; i++) {
		printf("%d to %d\n", from_sqr(moves.moves[i]), to_sqr(moves.moves[i]));
	}
	printf("Legal moves: %d\n", moves.count);
}

static inline void PositionPutPiece(Position* pos, PieceType pt, Color color, U16 sqr) {
	set_bit(pos->pieceBB[pt], sqr);
	set_bit(pos->colorBB[color], sqr);
	set_bit(pos->pieceBB[ANY], sqr);
	pos->board[sqr] = (char)(pt | (color << 4));
	pos->hash ^= ZHashGetRand(pt, color, sqr);
}


void PositionSystemInit() {
	for (char rank = 0; rank < 8; rank++) {
		for (char file = 0; file < 8; file++) {

			char up = 7 - rank;
			char down = rank;
			char left = file;
			char right = 7 - file;

			U16 sqr = rank * 8 + file;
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
			knight_control_map[sqr] = (char)pop_count(knight_moves);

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
			piece_attacks[ROOK][sqr] = rankBB(rank) ^ fileBB(file);

			// bishop
			// lazy for now lol this can be improved
			U64 bishop_att = 0ULL;
			for (int direction_ind = 4; direction_ind < 8; direction_ind++) {
				// loop to end of board
				int dist = num_squares_to_edge[sqr][direction_ind];
				for (int offset = 0; offset < dist; offset++) {
					int target_square = sqr + directions[direction_ind] * (offset + 1);
					set_bit(bishop_att, target_square);
				}
			}
			piece_attacks[BISHOP][sqr] = bishop_att;


			// King
			piece_attacks[KING][sqr] = GenKingAttacksBB(square_bb(sqr));
		}
	}

	// Init between bitboards and line bitboards
	for (U16 sq1 = 0; sq1 < 64; sq1++) {
		for (U16 sq2 = 0; sq2 < 64; sq2++) {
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
	for (U16 sq = a8; sq <= h1; sq++) {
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
			c = (char)tolower(c);
		}
		printf("%c", c);
		if (square_bb(sq) & FileHBB) {
			printf("\n");
		}
	}
	printf("\n");
	U64 hash = ZHash(pos);
	printf("Hash: 0x%" PRIx64 "\n", hash);
	printf("\n");
}



static inline void RecalculateTotalBitmasks(Position* pos) {

	pos->pieceBB[ANY] = pos->colorBB[WHITE] | pos->colorBB[BLACK];

	pos->blockers_for_king[WHITE] = 0ULL;
	pos->blockers_for_king[BLACK] = 0ULL;
}




void PositionInit(Position* pos) {
	memset(pos->pieceBB, 0ULL, sizeof(U64) * 7);
	memset(pos->colorBB, 0ULL, sizeof(U64) * 2);
	memset(pos->board, 0, sizeof(char) * 64);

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
	U64 king_bb = square_bb(pos->king_squares[color]);// Pieces(pos, KING, color);
	int king_pos = pos->king_squares[color];

	U64 piece_bbs[3];
	piece_bbs[0] = Pieces(pos, ROOK, color == WHITE ? BLACK : WHITE);
	piece_bbs[1] = Pieces(pos, BISHOP, color == WHITE ? BLACK : WHITE);
	piece_bbs[2] = Pieces(pos, QUEEN, color == WHITE ? BLACK : WHITE);

	
	for (int i = 0; i < 3; i++) {
		U64 pieces = piece_bbs[i];
		while (pieces) {
			U16 sqr = pop_lsb(&pieces);
			PieceType type = i == 0 ? ROOK : i == 1 ? BISHOP : QUEEN;

			U64 between = BetweenBB[sqr][king_pos];
			if (!between) {
				continue;
			}
			// take away king square
			between &= (~king_bb);
			// just squares for the ray of the attack
			U64 att_bb = attacks_bb(type, sqr, 0ULL);
			between &= att_bb;
			// see which pieces are in the way
			between &= pos->pieceBB[ANY];
			// if there are any of their own color between us
			// could be useful for discovered checks in the future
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

static inline void MovePiece(Position* pos, U16 from, U16 to, PieceType pt, Color color) {
	U64 move_bb = (square_bb(from) | square_bb(to));
	pos->pieceBB[pt] ^= move_bb;
	pos->colorBB[color] ^= move_bb;
	pos->board[from] = ANY;
	pos->board[to] = (char)(pt | (color << 4));

	pos->hash ^= ZHashGetRand(pt, pos->turn, from);
	pos->hash ^= ZHashGetRand(pt, pos->turn, to);
}


static inline void NegateCastling(Position *pos, Color color) {
	if (color == WHITE) {
		pos->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
	}
	else {
		pos->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
	}
}


static inline U64 IncrementHashEnPassant(Position* pos, U64 hash) {
	U16 capture_sqr = pos->en_passant_square;
	if (pos->turn == WHITE) {
		capture_sqr += 8;
	}
	else {
		capture_sqr -= 8;
	}
	pos->hash ^= ZHashGetRand(PAWN, !pos->turn, capture_sqr);
}


static inline U64 IncrementHash(Position *pos, U64 hash, U16 move) {
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	U16 special_type = get_special_type(move);
	// castling increment can be much better
	if ((pos->castling_rights & WHITE_CASTLE_KINGSIDE) && (from == h1 || to == h1 || from == e1)) {
		pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_KINGSIDE);
	} if ((pos->castling_rights & BLACK_CASTLE_KINGSIDE) && (from == h8 || to == h8 || from == e8)) {
		pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_KINGSIDE);
	} if ((pos->castling_rights & WHITE_CASTLE_QUEENSIDE) && (from == a1 || to == a1 || from == e1)) {
		pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_QUEENSIDE);
	} if ((pos->castling_rights & BLACK_CASTLE_QUEENSIDE) && (from == a8 || to == a8 || from == e8)) {
		pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_QUEENSIDE);
	}


	// increment the actual moving piece
	PieceType pt = PositionGetPiece(pos, from);
	pos->hash ^= ZHashGetRand(pt, pos->turn, from);
	pos->hash ^= ZHashGetRand(pt, pos->turn, to);

	// negate castling if the king moves
	if (pt == KING) {
		if (pos->turn == WHITE) {
			if (pos->castling_rights & WHITE_CASTLE_KINGSIDE) {
				pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_KINGSIDE);
			}
			if (pos->castling_rights & WHITE_CASTLE_QUEENSIDE) {
				pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_QUEENSIDE);
			}
		} else {
			if (pos->castling_rights & BLACK_CASTLE_KINGSIDE) {
				pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_KINGSIDE);
			} if (pos->castling_rights & BLACK_CASTLE_QUEENSIDE) {
				pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_QUEENSIDE);
			}
		}
	}


	// en passant and captures
	if (special_type == EN_PASSANT) {
		pos->hash = IncrementHashEnPassant(pos, pos->hash);
	} else if (pos->board[to] != ANY) {
		PieceType capture_type = PositionGetPiece(pos, to);
		pos->hash ^= ZHashGetRand(capture_type, !pos->turn, to);
	} if (special_type == PROMOTION) {
		U16 promotion_type = get_promotion_type(move);
		pos->hash ^= ZHashGetRand(PAWN, pos->turn, from);
		pos->hash ^= ZHashGetRand(promotion_type, pos->turn, to);
	}
	// increment en passant square
	if (pt == PAWN && abs(from - to) == 16) {
		U16 sqr = to + (pos->turn == WHITE ? 8 : -8);
		pos->hash ^= ZHashGetRandEnPassant(from % 8);
	}
	// finally increment turn
	pos->hash ^= ZHashGetRandTurn();
}


void PositionMakeMove(Position* pos, U16 move) {
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	U16 special_type = get_special_type(move);
	
	if ((pos->castling_rights & WHITE_CASTLE_KINGSIDE) && (from == h1 || to == h1 || from == e1)) {
		pos->castling_rights ^= WHITE_CASTLE_KINGSIDE;
		pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_KINGSIDE);
	} if ((pos->castling_rights & BLACK_CASTLE_KINGSIDE) && (from == h8 || to == h8 || from == e8)) {
		pos->castling_rights ^= BLACK_CASTLE_KINGSIDE;
		pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_KINGSIDE);
	} if ((pos->castling_rights & WHITE_CASTLE_QUEENSIDE) && (from == a1 || to == a1 || from == e1)) {
		pos->castling_rights ^= WHITE_CASTLE_QUEENSIDE;
		pos->hash ^= ZHashGetRandCastle(WHITE_CASTLE_QUEENSIDE);
	} if ((pos->castling_rights & BLACK_CASTLE_QUEENSIDE) && (from == a8 || to == a8 || from == e8)) {
		pos->castling_rights ^= BLACK_CASTLE_QUEENSIDE;
		pos->hash ^= ZHashGetRandCastle(BLACK_CASTLE_QUEENSIDE);
	}
	

	Color color = pos->turn;
	// captures
	if (special_type == EN_PASSANT) {

		U16 capture_sqr = pos->en_passant_square;
		if (color == WHITE) {
			capture_sqr += 8;
		} else {
			capture_sqr -= 8;
		}
		pop_bit(pos->colorBB[!color], capture_sqr);
		pop_bit(pos->pieceBB[PAWN], capture_sqr);
		pos->board[capture_sqr] = ANY;
		pos->hash ^= ZHashGetRand(PAWN, !color, capture_sqr);
	} else {
		if (pos->board[to] != ANY) {
			PieceType pt = PositionGetPiece(pos, to);
			pop_bit(pos->colorBB[!color], to);
			pop_bit(pos->pieceBB[pt], to);
			pos->board[to] = ANY;
			pos->hash ^= ZHashGetRand(pt, !color, to);
		}
	}
	pos->en_passant_square = 0;

	
	PieceType pt = PositionGetPiece(pos, from);
	MovePiece(pos, from, to, pt, color);
	// special types first
	if (special_type == CASTLING) {
		if (to % 8 == 6) {
			MovePiece(pos, to+1, to-1, ROOK, color);
		} else {
			MovePiece(pos, to - 2, to + 1, ROOK, color);
		}

		NegateCastling(pos, color);
		pos->castled |= color == WHITE ? WHITE_CASTLED : BLACK_CASTLED;
		pos->king_squares[color] = to;
	}
	
	if (special_type == PROMOTION) {
		// just make sure these work later cuz they dont now lol
		U16 promotion_type = get_promotion_type(move);
		pop_bit(pos->pieceBB[PAWN], from);
		pop_bit(pos->colorBB[color], from);
		pos->board[from] = ANY;
		pos->hash ^= ZHashGetRand(PAWN, color, from);
		// change these to put piece
		PieceType new_pt = ANY;
		if (promotion_type == PROMOTE_QUEEN) {
			new_pt = QUEEN;
		} else if (promotion_type == PROMOTE_KNIGHT) {
			new_pt = KNIGHT;
		} else if (promotion_type == PROMOTE_BISHOP) {
			new_pt = BISHOP;
		} else if (promotion_type == PROMOTE_ROOK) {
			new_pt = ROOK;
		} else {
			printf("Massive error!\n");
		}
		PositionPutPiece(pos, new_pt, color, to);
	}
	if (special_type == SPECIAL_TYPE_NONE) {
		// en passant square
		if (pt == PAWN) {
			if (abs(from - to) == 16) {
				U16 sqr = to + (color == WHITE ? 8 : -8);
				pos->en_passant_square = sqr;
			}
		} else if (pt == KING) {
			pos->king_squares[color] = to;
			NegateCastling(pos, color);
		}
	}

	if (pos->turn == WHITE) {
		pos->turn = BLACK;
	}
	else {
		pos->turn = WHITE;
	}

	pos->last_move = move;
	RecalculateTotalBitmasks(pos);
	RecalculateBlockers(pos, pos->turn);
	pos->is_check = PositionIsCheck(pos, pos->turn);
}


U64 attacks_bb(PieceType pt, U16 square, U64 occupied) {
	switch (pt) {
	case ROOK:
		return get_rook_attacks(square, occupied);
	case BISHOP:
		return get_bishop_attacks(square, occupied);
	case QUEEN:
		return attacks_bb(ROOK, square, occupied) | attacks_bb(BISHOP, square, occupied);
	case KNIGHT:
		return piece_attacks[KNIGHT][square];
	case KING:
		return piece_attacks[KING][square];
	}
	return 0ULL;
}




void PositionInitStartPos(Position *pos) {

	PositionLoadFen(pos, startpos_fen);
	return;

	pos->turn = WHITE;
	pos->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;
	pos->en_passant_square = 0;
	pos->castled = 0;
	pos->is_check = 0;
	pos->last_move = 0;

	RecalculateTotalBitmasks(pos);
}


static PieceType ascii_to_piece(char c) {
	c = (char)toupper(c);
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


void PositionLoadFen(Position *pos, const char* fen) {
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
	U16 en_passant_square = 0;
	if (fen[str_ind] == '-') {
		str_ind++;
	} else {
		U16 col = fen[str_ind] - 'a';
		U16 row = -(fen[str_ind+1] - '8');
		en_passant_square = row * 8 + col;
		str_ind += 2;
		pos->last_move |= EN_PASSANT;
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
	pos->hash = ZHash(pos);
}



//static inline void GenerateMoves(Position* position, U16 sqr, PieceType pt, Color turn) {
//
//}



Moves PositionGenerateMoves(Position* position, Color turn) {
	Moves moves;
	moves.count = 0;
	
	GenerateCastlingMoves(position, turn, &moves);

	U64 occupancy = position->pieceBB[ANY];
	U64 iter = position->colorBB[turn];

	// try having 12 bitboards instead of 14 again? you won't have to & every fucking time you want a piece anymore!
	while (iter) {
		U16 piece_pos = pop_lsb(&iter);
		PieceType pt = PositionGetPiece(position, piece_pos);
		if (pt == PAWN) {
			GeneratePawnMoves(position, piece_pos, turn, &moves);
		} else {
			U64 attacks = attacks_bb(pt, piece_pos, occupancy);
			while (attacks) {
				U16 dest = lsb(attacks);
				pop_bit(attacks, dest);
				AddMove(&moves, CreateMove(piece_pos, dest));
			}
		}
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



void GenerateKnightMoves(Position* position, U16 piece_pos, Color turn, Moves* moves) {
	U64 attacks = precomputed_knight_moves[piece_pos];
	while (attacks) {
		U16 target_square = lsb(attacks);
		pop_lsb_discard(&attacks);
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


void GeneratePawnMoves(Position* position, U16 piece_pos, Color turn, Moves* moves) {
	U64 all_pieces_bb = position->pieceBB[ANY];
	U16 move;
	U64 bb = square_bb(piece_pos);
	if (turn == WHITE) {
		if (!get_bit(all_pieces_bb, piece_pos - 8)) {
			move = CreateMove(piece_pos, piece_pos - 8);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				AddMove(moves, move);
				if ((bb & Rank2BB) && get_bit(all_pieces_bb, piece_pos - 16) == 0) {
					// double pawn push
					move = CreateMove(piece_pos, piece_pos - 16);
					AddMove(moves, move);
				}
			}
		} if (piece_pos % 8 != 0 && (get_bit(position->colorBB[BLACK], piece_pos - 9) || (position->en_passant_square && piece_pos - 9 == position->en_passant_square))) {
			move = CreateMove(piece_pos, piece_pos - 9);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (position->en_passant_square && piece_pos - 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->colorBB[BLACK], piece_pos - 7) || (position->en_passant_square && piece_pos - 7 == position->en_passant_square))) {
			move = CreateMove(piece_pos, piece_pos - 7);
			if (piece_pos / 8 == 1) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (position->en_passant_square && piece_pos - 7 == position->en_passant_square) {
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
		} if (piece_pos % 8 != 0 && (get_bit(position->colorBB[WHITE], piece_pos + 7) || (position->en_passant_square && piece_pos + 7 == position->en_passant_square))) {
			move = CreateMove(piece_pos, piece_pos + 7);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (position->en_passant_square && piece_pos + 7 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		} if (piece_pos % 8 != 7 && (get_bit(position->colorBB[WHITE], piece_pos + 9) || (position->en_passant_square && piece_pos + 9 == position->en_passant_square))) {
			move = CreateMove(piece_pos, piece_pos + 9);
			if (piece_pos / 8 == 6) {
				GenerateAndAppendPawnPromotions(move, moves);
			} else {
				if (position->en_passant_square && piece_pos + 9 == position->en_passant_square) {
					move |= EN_PASSANT;
				}
				AddMove(moves, move);
			}
		}
	}
}


// castling
void GenerateCastlingMoves(Position *position, Color turn, Moves *moves) {
	// kingside
	const int KINGSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	const int QUEENSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	U64 all_pieces = position->pieceBB[ANY];
	U16 move;
	if (position->castling_rights & KINGSIDE_RIGHTS) {
		U16 kingside_g_square;
		U16 kingside_f_square;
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
		if ((all_pieces & (1ULL << kingside_g_square)) == 0 &&
			(all_pieces & (1ULL << kingside_f_square)) == 0) {
			// can't castle kingside position startpos moves b1c3 c7c5 g1f3 b8c6 e2e3 a7a6 d2d3 g8f6 c1d2 b7b5 f1e2 d7d6 e1g1 c8g4 h2h3 b5b4 c3b1 g4f3 e2f3 d6d5 f1e1 c6e5 e3e4 d5d4 d2f4 e5f3 d1f3 a8a7 e4e5 f6d5 f4h6
			move = CreateMove(turn == WHITE ? e1 : e8, kingside_g_square);
			move |= CASTLING;
			AddMove(moves, move);
		}
	}
	if (position->castling_rights & QUEENSIDE_RIGHTS) {
		U16 queenside_b_square;
		U16 queenside_c_square;
		U16 queenside_d_square;
		if (turn == WHITE) {
			queenside_b_square = b1;
			queenside_c_square = c1;
			queenside_d_square = d1;
		}
		else {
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
	return move & 0x3F;
}


U16 get_promotion_type(U16 move) {
	return move & 0x3000;
}

U16 get_special_type(U16 move) {
	return move & 0xC000;
}


// Returns number of pieces attacking king
int PositionIsCheck(Position* position, Color turn) {
	U64 square_attackers = attackers_to(position, (U16)position->king_squares[turn], position->pieceBB[ANY]);
	square_attackers &= position->colorBB[!turn];

	if (square_attackers == 0) {
		return 0;
	}
	if (more_than_one(square_attackers)) {
		return 2;
	}
	return 1;
}


U64 attackers_to(Position *position, U16 target, U64 occupied) {
	U64 res = 0ULL;
	res |= PawnControlBB[WHITE][target] & Pieces(position, PAWN, WHITE);
	res |= PawnControlBB[BLACK][target] & Pieces(position, PAWN, BLACK);
	res |= precomputed_knight_moves[target] & position->pieceBB[KNIGHT];
	res |= attacks_bb(ROOK, target, occupied) & (position->pieceBB[ROOK] | position->pieceBB[QUEEN]);
	res |= attacks_bb(BISHOP, target, occupied) & (position->pieceBB[BISHOP] | position->pieceBB[QUEEN]);
	// add king attacks next
	res |= piece_attacks[KING][target] & position->pieceBB[KING];
	return res;
}


U64 Pieces(Position *position, PieceType pt, Color color) {
	return position->pieceBB[pt] & position->colorBB[color];
}


int does_piece_attack_square(Position* position, PieceType pt, U16 piece_pos, U16 target) {
	return square_bb(target) & attacks_bb(pt, piece_pos, position->pieceBB[ANY]);
}

int does_piece_attack_bb(Position* position, PieceType pt, U16 piece_pos, U64 target) {
	return (target & attacks_bb(pt, piece_pos, position->pieceBB[ANY])) ? 1 : 0;
}


// Just king moves and regular piece moves for now
int IsMoveLegal(Position* position, U16 move) {
	// double check
	if (square_bb(to_sqr(move)) & position->colorBB[position->turn]) {
		return 0;
	}
	if (position->is_check == 2 && PositionGetPiece(position, from_sqr(move)) != KING) {
		return 0;
	}


	U16 special = get_special_type(move);
	// En passant is legal if king is not attacked after move is made (rare case so this is ok)
	if (special == EN_PASSANT) {
		Position cp;
		memcpy(&cp, position, sizeof(Position));
		PositionMakeMove(&cp, move);
		RecalculateBlockers(&cp, position->turn);
		int is_check = PositionIsCheck(&cp, position->turn);
		if (is_check) {
			//DebugOutputPosition(&cp);
			return 0;
		}
		return 1;
	}

	else if (special == CASTLING) {
		U64 attacks = 0ULL;
		U16 sqr1, sqr2;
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
	U16 king_square = position->king_squares[position->turn];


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
		if (!IsMoveLegal(position, moves->moves[i])) {
			RemoveMove(moves, i);
			i--;
		}
		continue;
	}
}