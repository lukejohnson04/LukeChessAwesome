#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <inttypes.h>
#include <assert.h>

#include "Magic.h"
#include "Zoborist.h"
#include "Evaluate.h"
#include "Bitboard.h"

const int directions[8] = {
	8, -8, -1, 1, 7, -7, 9, -9
};


#define CAPTURE_PAWN 1
#define CAPTURE_KNIGHT 2
#define CAPTURE_BISHOP 3
#define CAPTURE_ROOK 4
#define CAPTURE_QUEEN 5


char num_squares_to_edge[64][8];

U64 LineBB[64][64];
U64 BetweenBB[64][64];
U64 PawnControlBB[2][64];


const char startpos_fen[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

void GenerateCastlingMoves(Position* position, Color turn, Moves* moves);
static inline void GeneratePawnMoves(Position* position, Color turn, Moves* moves, U64 target);
static inline void PositionGeneratePieceMoves(Position* position, Moves* moves, const PieceType pt, Color turn, U64 target);
static inline void PositionGenerateKingMoves(Position *position, Moves *moves, Color turn, U64 target);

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
		output_move_str(moves.moves[i]);
		printf("\n");
	}
	printf("Legal moves: %d\n", moves.count);
}


static inline void PositionPutPiece(Position* pos, PieceType pt, Color color, U16 sqr) {
	set_bit(pos->pieceBB[pt], sqr);
	set_bit(pos->pieceBB[ANY], sqr);
	set_bit(pos->colorBB[color], sqr);
	pos->board[sqr] = (char)(pt | (color << 4));
	#ifdef DEBUG
	if (pt == ANY) {
		printf("ERROR!312323\n");
	}
	#endif
	if (pt == PAWN) {
		pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, sqr);
	}
	pos->st->hash ^= ZHashGetRand(pt, color, sqr);
	pos->piece_count[pt + color*7]++;
	pos->piece_count[color*7]++;
}

static inline void MovePiece(Position* pos, U16 from, U16 to) {
	Color color = PositionGetColor(pos, from);
	PieceType pt = PositionGetPiece(pos, from);
	U64 move_bb = (square_bb(from) | square_bb(to));
#ifdef DEBUG
	if (pt == ANY) {
		printf("ERROR!99999\n");
		DebugOutputPosition(pos);
		output_move_str(pos->st->last_move);
		printf("\nFrom %d to %d\n",from,to);
	}
#endif
	pos->pieceBB[pt] ^= move_bb;
	pos->pieceBB[ANY] ^= move_bb;
	pos->colorBB[color] ^= move_bb;
	pos->board[from] = ANY;
	pos->board[to] = (char)(pt | (color << 4));
	// update hash
	if (pt == PAWN) {
		pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, from);
		pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, to);
	}
	pos->st->hash ^= ZHashGetRand(pt, color, from);
	pos->st->hash ^= ZHashGetRand(pt, color, to);
}

static inline void RemovePiece(Position* pos, U16 sqr) {
	Color color = PositionGetColor(pos, sqr);
	PieceType pt = PositionGetPiece(pos, sqr);
#ifdef DEBUG
	if (pt == ANY) {
		printf("ERROR!555923\n");
	} else if (pt == KING) {
		printf("Tried to remove king!!!\n");
		DebugOutputPosition(pos);
		output_move_str(pos->st->last_move);
		printf("\n");
		assert(0);
	}
#endif
	if (pt == PAWN) {
		pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, sqr);
	}
	pop_bit(pos->pieceBB[pt], sqr);
	pop_bit(pos->colorBB[color], sqr);
	pop_bit(pos->pieceBB[ANY], sqr);
	pos->board[sqr] = ANY;
	// pop piece from hash
	pos->st->hash ^= ZHashGetRand(pt, color, sqr);
	pos->piece_count[pt + color*7]--;
	pos->piece_count[color*7]--;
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
			num_squares_to_edge[sqr][4] = MIN(up, left);
			num_squares_to_edge[sqr][5] = MIN(down, right);
			num_squares_to_edge[sqr][6] = MIN(up, right);
			num_squares_to_edge[sqr][7] = MIN(down, left);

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
			// queen is just rook + bishop
			piece_attacks[QUEEN][sqr] = piece_attacks[ROOK][sqr] | bishop_att;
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
			//set_bit(BetweenBB[sq1][sq2], sq2);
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
	printf("Hash: 0x%llu" PRIx64 "\n", pos->st->hash);
	printf("Pawn: 0x%llu" PRIx64 "\n", pos->st->hash_pawns);
	printf("\n");
}



static inline void RecalculateTotalBitmasks(Position* pos) {
	pos->pieceBB[ANY] = pos->colorBB[WHITE] | pos->colorBB[BLACK];
}


void PositionInit(Position* pos) {
	memset(pos->pieceBB, 0ULL, sizeof(U64) * 7);
	memset(pos->colorBB, 0ULL, sizeof(U64) * 2);
	memset(pos->board, 0, sizeof(U8) * 64);
	memset(pos->piece_count, 0, sizeof(U8) * 7 * 2);
	memset(pos->states, 0, sizeof(pos->states));

	pos->turn = WHITE;
	pos->halfmove_clock = 0;
	pos->fullmove_counter = 0;
	
	pos->king_squares[0] = 0;
	pos->king_squares[1] = 0;

	pos->st = pos->states;
	MakeState(pos->st);
	pos->st->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;
	pos->ply=0;
}



U64 CalculateBlockers(Position* pos, Color color) {
	U64 blockers = 0ULL;
	//U64 king_bb = square_bb(pos->king_squares[color]);// Pieces(pos, KING, color);
	U16 king_pos = pos->king_squares[color];
	U64 enemies = pos->colorBB[!color];
	
	const U64 rook_attacks = enemies & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]) & piece_attacks[ROOK][king_pos];
	const U64 bishop_attacks =  enemies & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]) & piece_attacks[BISHOP][king_pos];
	U64 attacks = rook_attacks | bishop_attacks;
	//rook_attacks &= (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]) & enemies;
	while (attacks) {
		U16 sqr = pop_lsb(&attacks);

		U64 between = BetweenBB[sqr][king_pos];
		//pop_bit(between, king_pos);
		// if attack piece is hugging king its definitely check
		if (!between) {
			set_bit(blockers, king_pos);
			pos->st->is_check = 1;
			continue;
		}
		const U64 enemies_between = between & enemies;
		if (enemies_between) {
			continue;
		}
		const U64 same_color_blockers = between & pos->colorBB[color];
		if (!same_color_blockers) {
			set_bit(blockers, king_pos);
			pos->st->is_check = 1;
			continue;
		}
		// if theres exactly one piece of our own color blocking the attack...
		if (!more_than_one(same_color_blockers)) {
			set_bit(blockers, lsb(same_color_blockers));
		}
	}
	/*for (PieceType pt = BISHOP; pt <= QUEEN; pt++) {
		U64 pieces = pos->pieceBB[pt] & enemies;
		while (pieces) {
			const U16 piece_pos = pop_lsb(&pieces);
			U64 pseudo_attacks = piece_attacks[pt][piece_pos];
			if (get_bit(pseudo_attacks, king_pos) == 0) {
				continue;
			}
			const U64 between = BetweenBB[piece_pos][king_pos];
			pseudo_attacks = between & pos->pieceBB[ANY];
			int pop = pop_count(pseudo_attacks);
			if (pop_count(pseudo_attacks) == 1) {
				blockers |= king_bb;
			} else if (pop == 2) {
				pseudo_attacks ^= king_bb;
				set_bit(blockers, lsb(pseudo_attacks));
			}
			// U16 sqr = pop_lsb(&pieces);

			// if (!aligned(sqr, king_pos)) {
			// 	continue;
			// }
			// U64 between = BetweenBB[sqr][king_pos];
			// // just squares for the ray of the attack
			// U64 att_bb = attacks_bb(pt, sqr, pos->pieceBB[ANY]);
			// if (att_bb & king_bb) {
			// 	// in check
			// 	blockers |= king_bb;
			// 	continue;
			// }

			// att_bb = piece_attacks[pt][sqr];
			// // take away king square
			// between &= (~king_bb);
			// between &= att_bb;
			// if (between & enemies) {
			// 	continue;
			// }
			// // see which pieces are in the way
			// between &= pos->colorBB[color];
			// // if there are any of their own color between us
			// // could be useful for discovered checks in the future

			// // we now have all the pieces between the sniper and the king. If there is exactly ONE piece
			// // of our same color, the king will be in check if it moves, so we add it to our bitboard of blockers.
			// if (between) {
			// 	if (!more_than_one(between)) {
			// 		set_bit(blockers, lsb(between));
			// 	}
			// }
		}
	}
	*/
	return blockers;
}

static inline U64 CalculateControlSquares(Position *pos, Color color) {
	U64 res = 0ULL;
	const U64 color_bb = pos->colorBB[color];
	const U64 pawns = pos->pieceBB[PAWN] & color_bb;
	U64 pieces = color_bb & (~pos->pieceBB[PAWN]);
	while (pieces) {
		U16 square = pop_lsb(&pieces);
		PieceType pt = PositionGetPiece(pos, square);
		res |= attacks_bb(pt, square, pos->pieceBB[ANY]);
	}
	// control
	U64 forward = pawns;
	if (color == WHITE) {
		forward >>= 8;
	} else {
		forward <<= 8;
	}
	res |= (forward & not_a_file) >> 1;
	res |= (forward & not_h_file) << 1;
	return res;
}

inline U64 PositionGetControlBB(Position *position, Color turn) {
	// if already generated, return it
	if (!position->st->flag_generated_control[turn]) {
		position->st->control[turn] = CalculateControlSquares(position,turn);
		position->st->flag_generated_control[turn] = 1;
	}
	// otherwise generate it and return it
	return position->st->control[turn];
}

void RecalculateControlSquares(Position *pos) {
	const U64 pawns = pos->pieceBB[PAWN];
	U64 pieces = pos->pieceBB[ANY] ^ pawns;
	while (pieces) {
		U16 square = pop_lsb(&pieces);
		PieceType pt = PositionGetPiece(pos, square);
		Color p_color = PositionGetColor(pos, square);
		pos->st->control[p_color] |= attacks_bb(pt, square, pos->pieceBB[ANY]);
	}
	const U64 white_pawns = pawns & pos->colorBB[WHITE];
	const U64 black_pawns = pawns & pos->colorBB[BLACK];
	// control
	pos->st->control[WHITE] |= ((white_pawns & not_a_file) >> 9);
	pos->st->control[WHITE] |= ((white_pawns & not_h_file) >> 7);
	pos->st->control[BLACK] |= ((black_pawns & not_a_file) << 7);
	pos->st->control[BLACK] |= ((black_pawns & not_h_file) << 9);
	pos->st->flag_generated_control[WHITE] = 1;
	pos->st->flag_generated_control[BLACK] = 1;
}


static inline void NegateCastling(int *castling_rights, Color color) {
	if (color == WHITE) {
		*castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
	} else {
		*castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
	}
}


static inline PieceType promotion_type_to_pt(U16 promotion_type) {
	switch (promotion_type) {
	case PROMOTE_BISHOP:
		return BISHOP;
	case PROMOTE_ROOK:
		return ROOK;
	case PROMOTE_QUEEN:
		return QUEEN;
	case PROMOTE_KNIGHT:
		return KNIGHT;
	}
	return ANY;
}


void PositionSwitchTurn(Position *pos) {
	pos->turn = !pos->turn;
	pos->st->hash ^= ZHashGetRandTurn();
}


void PositionMakeNullMove(Position* pos) {
	const int prev_ep = pos->st->en_passant_square;
	const int prev_static_eval = pos->st->static_eval;
	
	pos->st++;
	*pos->st = *(pos->st-1);


	if (prev_ep) {
		pos->st->hash ^= ZHashGetRandEnPassant(prev_ep%8);
		pos->st->en_passant_square = 0;
	}
	pos->st->captured = 0;
	pos->st->captured_piece = ANY;
	pos->st->is_check = 0;
	pos->st->last_move = MOVE_NULL;
	pos->st->static_eval = prev_static_eval == EVAL_NONE ? EVAL_NONE : -prev_static_eval;

	PositionSwitchTurn(pos);
	pos->st->blockers_for_king[pos->turn] = CalculateBlockers(pos, pos->turn);

	pos->ply++;
}


void PositionUnmakeNullMove(Position* pos) {
	PositionSwitchTurn(pos);
	pos->st--;
	pos->ply--;
	// if (pos->st->en_passant_square) {
	// 	pos->st->hash ^= ZHashGetRandEnPassant(pos->st->en_passant_square);
	// }
}

U64 PositionCalculateHashAfterMove(Position *pos, U16 move) {
	U64 hash = pos->st->hash;
	Color color = pos->turn;
	U16 prev_ep_square = pos->st->en_passant_square;
	U16 special_type = get_special_type(move);
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	PieceType pt = PositionGetPiece(pos,from);
	int castling_rights = pos->st->castling_rights;

	if (prev_ep_square) {
		hash ^= ZHashGetRandEnPassant(prev_ep_square % 8);
	}

	hash ^= ZHashGetRandCastle(castling_rights);
	if ((castling_rights & WHITE_CASTLE_KINGSIDE) && (from == h1 || to == h1 || from == e1)) {
		castling_rights ^= WHITE_CASTLE_KINGSIDE;
	} if ((castling_rights & BLACK_CASTLE_KINGSIDE) && (from == h8 || to == h8 || from == e8)) {
		castling_rights ^= BLACK_CASTLE_KINGSIDE;
	} if ((castling_rights & WHITE_CASTLE_QUEENSIDE) && (from == a1 || to == a1 || from == e1)) {
		castling_rights ^= WHITE_CASTLE_QUEENSIDE;
	} if ((castling_rights & BLACK_CASTLE_QUEENSIDE) && (from == a8 || to == a8 || from == e8)) {
		castling_rights ^= BLACK_CASTLE_QUEENSIDE;
	}

	if (special_type == EN_PASSANT) {
		U16 capture_sqr = prev_ep_square;
		if (color == WHITE) {
			capture_sqr += 8;
		} else {
			capture_sqr -= 8;
		}
		hash ^= ZHashGetRand(PAWN, !color, capture_sqr);
	} else {
		if (pos->board[to] != ANY) {
			PieceType captured_pt = PositionGetPiece(pos, to);
			hash ^= ZHashGetRand(captured_pt, !color, to);
		}
	}
	if (special_type == CASTLING) {
		if (to % 8 == 6) {
			hash ^= ZHashGetRand(ROOK, color, to+1);
			hash ^= ZHashGetRand(ROOK, color, to-1);
		} else {
			hash ^= ZHashGetRand(ROOK, color, to-2);
			hash ^= ZHashGetRand(ROOK, color, to+1);
		}
		NegateCastling(&castling_rights,color);
	}
	if (special_type == PROMOTION) {
		// just make sure these work later cuz they dont now lol
		U16 promotion_type = get_promotion_type(move);
		hash ^= ZHashGetRand(PAWN, color, from);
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
		}
		hash ^= ZHashGetRand(new_pt, color, to);
	} else {
		hash ^= ZHashGetRand(pt, color, from);
		hash ^= ZHashGetRand(pt, color, to);
		if (special_type == SPECIAL_TYPE_NONE) {
			// en passant square
			if (pt == PAWN) {
				if (abs(from - to) == 16) {
					U16 sqr = to + (color == WHITE ? 8 : -8);
					hash ^= ZHashGetRandEnPassant(sqr % 8);
				}
			} else if (pt == KING) {
				NegateCastling(&castling_rights, color);
			}
		}
	}
	hash ^= ZHashGetRandTurn();
	hash ^= ZHashGetRandCastle(castling_rights);
	return hash;
}
// TODO: test this hash calculation

void PositionMakeMove(Position* pos, U16 move) {
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	U16 special_type = get_special_type(move);

	pos->st++;
	pos->st->is_check=0;
	pos->st->en_passant_square=0;
	pos->st->blockers_for_king[WHITE] = 0ULL;
	pos->st->blockers_for_king[BLACK] = 0ULL;
	pos->st->captured_piece = PIECE_NONE;
	pos->st->static_eval = EVAL_NONE;
	pos->st->en_passant_square=0;

	// copy old hash over as a starting point
	pos->st->hash = 		(pos->st-1)->hash;
	pos->st->hash_pawns = 	(pos->st-1)->hash_pawns;

	pos->st->castling_rights = (pos->st-1)->castling_rights;
	pos->st->castled = (pos->st-1)->castled;
	pos->st->last_move = move;

	pos->st->flag_generated_control[WHITE]=0;
	pos->st->flag_generated_control[BLACK]=0;
	pos->st->control[WHITE] = 0ULL;
	pos->st->control[BLACK] = 0ULL;

	// xor out old
	pos->st->hash ^= ZHashGetRandCastle(pos->st->castling_rights);
	const U16 prev_ep_square = (pos->st-1)->en_passant_square;
	if (prev_ep_square) {
		pos->st->hash ^= ZHashGetRandEnPassant(prev_ep_square % 8);
	}

	if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) && (from == h1 || to == h1 || from == e1)) {
		pos->st->castling_rights ^= WHITE_CASTLE_KINGSIDE;
	} if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) && (from == h8 || to == h8 || from == e8)) {
		pos->st->castling_rights ^= BLACK_CASTLE_KINGSIDE;
	} if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) && (from == a1 || to == a1 || from == e1)) {
		pos->st->castling_rights ^= WHITE_CASTLE_QUEENSIDE;
	} if ((pos->st->castling_rights & BLACK_CASTLE_QUEENSIDE) && (from == a8 || to == a8 || from == e8)) {
		pos->st->castling_rights ^= BLACK_CASTLE_QUEENSIDE;
	}
	

	Color color = pos->turn;
	// captures
	if (special_type == EN_PASSANT) {

		U16 capture_sqr = prev_ep_square;
		// ... can't this be computer when ep square is made???
		if (color == WHITE) {
			capture_sqr += 8;
		} else {
			capture_sqr -= 8;
		}
		pos->st->captured = 1;
		pos->st->captured_piece = PAWN;
		RemovePiece(pos, capture_sqr);
	} else {
		if (pos->board[to] != ANY) {
			pos->st->captured = 1;
			pos->st->captured_piece = PositionGetPiece(pos, to);
			RemovePiece(pos, to);
		} else {
			pos->st->captured = 0;
		}
	}

	
	PieceType pt = PositionGetPiece(pos, from);
	// special types first
	if (special_type == CASTLING) {
		if (to % 8 == 6) {
			MovePiece(pos, to+1, to-1);
		} else {
			MovePiece(pos, to - 2, to + 1);
		}

		NegateCastling(&pos->st->castling_rights, color);
		pos->st->castled |= color == WHITE ? WHITE_CASTLED : BLACK_CASTLED;
		pos->king_squares[color] = to;
	}
	
	if (special_type == PROMOTION) {
		// just make sure these work later cuz they dont now lol
		U16 promotion_type = get_promotion_type(move);
		RemovePiece(pos, from);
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
		}
		assert(new_pt == QUEEN || new_pt == KNIGHT || new_pt == ROOK || new_pt == BISHOP);
		PositionPutPiece(pos, new_pt, color, to);
	} else {
		MovePiece(pos, from, to);
		if (special_type == SPECIAL_TYPE_NONE) {
			// en passant square
			if (pt == PAWN) {
				if (abs(from - to) == 16) {
					U16 sqr = to + (color == WHITE ? 8 : -8);
					pos->st->en_passant_square = sqr;
					pos->st->hash ^= ZHashGetRandEnPassant(sqr % 8);
				}
			} else if (pt == KING) {
				pos->king_squares[color] = to;
				NegateCastling(&pos->st->castling_rights, color);
			}
		}
	}


	PositionSwitchTurn(pos);
	pos->st->last_move = move;
	
	// pos->st->king_squares[0] = pos->king_squares[0];
	// pos->st->king_squares[1] = pos->king_squares[1];

	// xor in new
	pos->st->hash ^= ZHashGetRandCastle(pos->st->castling_rights);
	//RecalculateTotalBitmasks(pos);
	// note: calculate blockers also calculates if the position is check
	pos->st->blockers_for_king[pos->turn] = CalculateBlockers(pos, pos->turn);
	
	pos->st->is_check = PositionIsCheck(pos, pos->turn);
	// update controlled squares
	//RecalculateControlSquares(pos);
	pos->piece_count_total = pos->piece_count[WHITE*7] + pos->piece_count[BLACK*7] - (2 + pos->piece_count[PAWN + WHITE*7] + pos->piece_count[PAWN + BLACK*7]);
	pos->ply++;
}


void PositionUnmakeMove(Position *pos) {
	PositionState undo_state = *pos->st;
	pos->st--;
	const U64 old_hash = pos->st->hash;
	const U64 old_hash_pawns = pos->st->hash_pawns;
	U16 move = undo_state.last_move;

	PositionSwitchTurn(pos);
	U16 special = get_special_type(move);
	
	// captures - en passant or normal
	if (special == PROMOTION) {
		RemovePiece(pos, to_sqr(move));
		PositionPutPiece(pos, PAWN, pos->turn, from_sqr(move));
	} else {
		MovePiece(pos, to_sqr(move), from_sqr(move));
	} if (undo_state.captured) {
		U16 capture_square = to_sqr(move);
		if (special == EN_PASSANT) {
			capture_square += pos->turn == WHITE ? 8 : -8;
		}
		PositionPutPiece(pos, undo_state.captured_piece, !pos->turn, capture_square);
	} if (special == CASTLING) {
		// move rook back, update castling rights
		if (to_sqr(move) == g1) {
			MovePiece(pos, f1, h1);
		} else if (to_sqr(move) == g8) {
			MovePiece(pos, f8, h8);
		} else if (to_sqr(move) == c1) {
			MovePiece(pos, d1, a1);
		} else if (to_sqr(move) == c8) {
			MovePiece(pos, d8, a8);
		}
	}
	pos->king_squares[0] = lsb(pos->pieceBB[KING] & pos->colorBB[WHITE]);
	pos->king_squares[1] = lsb(pos->pieceBB[KING] & pos->colorBB[BLACK]);
	pos->st->hash = old_hash;
	pos->st->hash_pawns = old_hash_pawns;

	pos->piece_count_total = pos->piece_count[WHITE*7] + pos->piece_count[BLACK*7] - (2 + pos->piece_count[PAWN + WHITE*7] + pos->piece_count[PAWN + BLACK*7]);
	pos->ply--;
}


void PositionInitStartPos(Position *pos) {
	PositionLoadFen(pos, startpos_fen);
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
	pos->st->castling_rights = castling_rights;
	// en passant square
	U16 en_passant_square = 0;
	if (fen[str_ind] == '-') {
		str_ind++;
	} else {
		U16 col = fen[str_ind] - 'a';
		U16 row = -(fen[str_ind+1] - '8');
		en_passant_square = row * 8 + col;
		str_ind += 2;
		pos->st->last_move |= EN_PASSANT;
	}
	pos->st->en_passant_square = en_passant_square;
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
	// pos->st->king_squares[0] = pos->king_squares[0];
	// pos->st->king_squares[1] = pos->king_squares[1];

	RecalculateTotalBitmasks(pos);
	pos->st->blockers_for_king[pos->turn] = CalculateBlockers(pos, pos->turn);
	pos->st->blockers_for_king[!pos->turn] = CalculateBlockers(pos, !pos->turn);

	pos->st->castled = 0;
	pos->st->hash = ZHash(pos);
	RecalculateControlSquares(pos);
}

Moves PositionGenerateEvasions(Position* position, Color turn) {
	Moves moves;
	moves.count = 0;
	const U64 occupancy = position->pieceBB[ANY];
	U64 poss_squares = ~position->colorBB[turn];

	U16 king_pos = position->king_squares[turn];
	const U64 king_bb = square_bb(king_pos);


	//const U64 controlled = PositionGetControlBB(position, !turn);
	//PositionGenerateKingMoves(position, &moves, position->turn, poss_squares);
	// king captures and evasions
	{
		U64 king_moves = piece_attacks[KING][king_pos] & poss_squares;//& ~(controlled);
		while (king_moves) {
			U16 target = pop_lsb(&king_moves);
			if (attackers_to_col(position, target, position->pieceBB[ANY] & (~king_bb), !turn) == 0ULL) {
				AddMove(&moves, CreateMove(king_pos, target));
			}
		}
	}
	// only generate blocks and captures
	U64 king_attackers = attackers_to_col(position, king_pos, occupancy, !turn);
	// double check
	if (more_than_one(king_attackers)) {
		return moves;
	}
	// capture
	poss_squares = king_attackers;
	// block
	const U64 between = BetweenBB[king_pos][lsb(king_attackers)];
	poss_squares |= between;

	// pawn moves
	// Currently doesnt check for pins
	const int start_ind = moves.count;
	GeneratePawnMoves(position, turn, &moves, poss_squares);
	
	for (int ind=start_ind; ind<moves.count; ind++) {
		if (!IsMoveLegal(position, moves.moves[ind])) {
			RemoveMove(&moves, ind);
			ind--;
		}
	}
	PositionGeneratePieceMoves(position, &moves, KNIGHT, turn, poss_squares);
	PositionGeneratePieceMoves(position, &moves, BISHOP, turn, poss_squares);
	PositionGeneratePieceMoves(position, &moves, ROOK, turn, poss_squares);
	PositionGeneratePieceMoves(position, &moves, QUEEN, turn, poss_squares);
	return moves;
}

static inline void PositionGeneratePieceMoves(Position* position, Moves* moves, const PieceType pt, Color turn, U64 target) {
	U64 bb = position->pieceBB[pt] & position->colorBB[turn];
	int cnt = pop_count(bb);
	while (cnt--) {
		U16 piece_pos = pop_lsb(&bb);
		U64 attacks = attacks_bb(pt, piece_pos, position->pieceBB[ANY]) & target;
		if (get_bit(position->st->blockers_for_king[turn], piece_pos)) {
			attacks &= LineBB[piece_pos][position->king_squares[turn]];
		}
		while (attacks) {
			moves->moves[moves->count++] = CreateMove(piece_pos, pop_lsb(&attacks));
		}
	}
}

static inline void PositionGenerateKingMoves(Position *position, Moves *moves, Color turn, U64 target) {
	const U16 king_sqr = position->king_squares[turn];
	U64 attacks = piece_attacks[KING][king_sqr] & target;

	while (attacks) {
		moves->moves[moves->count++] = CreateMove(king_sqr, pop_lsb(&attacks));
	}
}


// TODO: different protocol for generating moves based on whether you're in check or not
Moves PositionGenerateMoves(Position* position, Color turn, MoveType type) {
	if (position->st->is_check || type == MOVE_TYPE_EVASION) {
		return PositionGenerateEvasions(position, turn);
	}

	Moves moves;
	moves.count = 0;
	
	U64 target=0ULL;
	if (type != MOVE_TYPE_CAPTURE && type != MOVE_TYPE_THREAT) {
	 	target = ~position->colorBB[turn];
	} else if (type != MOVE_TYPE_CHECK) {
		// for MOVE_TYPE_THREAT and MOVE_TYPE_CAPTURE,
		// target simply stores all possible squares you can capture on
		// for MOVE_TYPE_THREAT, this is OR'd with attack bb squares that would
		// attack the king for each respective piece type
	 	target = position->colorBB[!turn];
	}


	// king and pawn are the only pieces capable of generating illegal moves - for now
	// pawns can move to any square that doesn't also have a piece of the same color on it
	if (type == MOVE_TYPE_CHECK || type == MOVE_TYPE_THREAT) {
		// U64 pieces_no_king = position->pieceBB[ANY] ^ square_bb(position->king_squares[!turn]);
		U64 pawn_check_bb = PawnControlBB[turn][position->king_squares[!turn]];
		GeneratePawnMoves(position, turn, &moves, target | pawn_check_bb);
		PositionRemoveIllegalMoves(position, &moves);
		if (type == MOVE_TYPE_THREAT) {
			// generate king captures
			const U64 controlled = PositionGetControlBB(position, !turn);
			PositionGenerateKingMoves(position, &moves, turn, target & (~controlled));
		}

		// generates checks for the most part but not discovered checks lol
		PositionGeneratePieceMoves(position, &moves, KNIGHT, turn, target | (~position->colorBB[turn] & piece_attacks[KNIGHT][position->king_squares[!turn]]));
		PositionGeneratePieceMoves(position, &moves, BISHOP, turn, target | (~position->colorBB[turn] & attacks_bb(BISHOP,position->king_squares[!turn],position->pieceBB[ANY])));
		PositionGeneratePieceMoves(position, &moves, ROOK, turn, target | (~position->colorBB[turn] & attacks_bb(ROOK,position->king_squares[!turn],position->pieceBB[ANY])));
		PositionGeneratePieceMoves(position, &moves, QUEEN, turn, target | (~position->colorBB[turn] & attacks_bb(QUEEN,position->king_squares[!turn],position->pieceBB[ANY])));
	} else { // 7r/pp1rkp1p/2np2p1/4p2n/2B1P2P/2P1BP2/PP3PR1/1K1R4 w - - 1 20
		U64 pawn_target = target;
		if (position->st->en_passant_square) {
	 		set_bit(pawn_target, position->st->en_passant_square);
	 	}
		GeneratePawnMoves(position, turn, &moves, pawn_target);
		PositionRemoveIllegalMoves(position, &moves);
		if (type != MOVE_TYPE_CAPTURE) {
			GenerateCastlingMoves(position, turn, &moves);
		}
		const U64 controlled = PositionGetControlBB(position, !turn);
		PositionGenerateKingMoves(position, &moves, turn, target & (~controlled));

		PositionGeneratePieceMoves(position, &moves, KNIGHT, turn, target);
		PositionGeneratePieceMoves(position, &moves, BISHOP, turn, target);
		PositionGeneratePieceMoves(position, &moves, ROOK, turn, target);
		PositionGeneratePieceMoves(position, &moves, QUEEN, turn, target);
	}

	return moves;
}


static inline int friendly_piece_on_square(Position* position, int target_square, Color turn) {
	if (position->colorBB[turn] & square_bb(target_square)) {
		return 1;
	}
	return 0;
}

static inline int enemy_piece_on_square(Position* position, int target_square, Color turn) {
	return friendly_piece_on_square(position, target_square, turn == WHITE ? BLACK : WHITE);
}


void GenerateKnightMoves(Position* position, U16 piece_pos, Color turn, Moves* moves) {
	U64 attacks = piece_attacks[KNIGHT][piece_pos];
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


inline void GeneratePawnMoves(Position* position, Color turn, Moves* moves, U64 target) {
	U64 pawns_bb = position->pieceBB[PAWN] & position->colorBB[turn];
	U64 pawns_rank7 = pawns_bb;
	if (turn == WHITE ) {
		pawns_rank7 &= Rank7BB;
	} else {
		pawns_rank7 &= Rank2BB;
	}

	pawns_bb ^= pawns_rank7;

	U64 enemies = position->colorBB[!turn];
	U64 free_spaces = ~(position->pieceBB[ANY]);
	
	// there are 5 parts to generating a pawns moves
	U64 forward 	= turn == WHITE ? (pawns_bb >> 8) : (pawns_bb << 8);
	U64 diagleft 	= (forward & not_a_file) >> 1;
	U64 diagright 	= (forward & not_h_file) << 1;

	forward &= free_spaces;
	U64 forward_dbl = forward & (turn == WHITE ? Rank3BB : Rank6BB);
	forward_dbl 	= (turn == WHITE ? (forward_dbl >> 8) : (forward_dbl << 8));
	forward_dbl &= free_spaces;
	// update squares controlled by pawns
	//position->st->control[turn] |= diagleft | diagright;
	
	{
		// 1. Directly forward move
		forward &= target;
		while (forward) {
			U16 to = pop_lsb(&forward);
			U16 move = CreateMove(to + (turn == WHITE ? 8 : -8), to);
			AddMove(moves, move);
		}

		// 2. Double pawn move
		forward_dbl &= target;
		while (forward_dbl) {
			U16 to = pop_lsb(&forward_dbl);
			U16 move = CreateMove(to + (turn == WHITE ? 16 : -16), to);
			AddMove(moves, move);
		}
	}
	// 3. captures and en passant
	{
		diagleft &= enemies & target;
		diagright &= enemies & target;
		while (diagleft) {
			U16 to = pop_lsb(&diagleft);
			U16 move = CreateMove(to + (turn == WHITE ? 9 : -7), to);
			AddMove(moves, move);
		}
		while (diagright) {
			U16 to = pop_lsb(&diagright);
			U16 move = CreateMove(to + (turn == WHITE ? 7 : -9), to);
			AddMove(moves, move);
		}
		if (position->st->en_passant_square) {
			U64 ep_capture_bb = pawns_bb & PawnControlBB[turn][position->st->en_passant_square];
			while (ep_capture_bb) {
				U16 from = pop_lsb(&ep_capture_bb);
				U16 move = CreateMove(from, position->st->en_passant_square) | EN_PASSANT;
				AddMove(moves, move);
			}
		}
	}
	// 4. promotions
	if (pawns_rank7) {
		U64 promotions;
		if (turn == WHITE) {
			promotions = (pawns_rank7 >> 8);
		} else {
			promotions = (pawns_rank7 << 8);
		}
		U64 promotions_left = ((promotions & not_a_file) >> 1) & enemies & target;
		U64 promotions_right = ((promotions & not_h_file) << 1) & enemies & target;
		promotions &= free_spaces & target;
		while (promotions) {
			U16 to = pop_lsb(&promotions);
			U16 move = CreateMove(to + (turn == WHITE ? 8 : -8), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
		while (promotions_left) {
			U16 to = pop_lsb(&promotions_left);
			U16 move = CreateMove(to + (turn == WHITE ? 9 : -7), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
		while (promotions_right) {
			U16 to = pop_lsb(&promotions_right);
			U16 move = CreateMove(to + (turn == WHITE ? 7 : -9), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
	}
}


// castling
// this should be easy to only generate legal ones
void GenerateCastlingMoves(Position *position, Color turn, Moves *moves) {
	// assumes position isn't check
	// kingside
	const int KINGSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	const int QUEENSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	const U64 all_pieces = position->pieceBB[ANY];
	U16 move;
	if (position->st->castling_rights & KINGSIDE_RIGHTS) {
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
		U64 path_bb = 0ULL;
		set_bit(path_bb, kingside_g_square);
		set_bit(path_bb, kingside_f_square);
		path_bb &= position->pieceBB[ANY];
		U64 attacks = 0ULL;
		attacks |= attackers_to_col(position, kingside_f_square, all_pieces, !position->turn);
		attacks |= attackers_to_col(position, kingside_g_square, all_pieces, !position->turn);
		if (attacks == 0 && path_bb == 0) {
			// castle kingside
			move = CreateMove(turn == WHITE ? e1 : e8, kingside_g_square);
			move |= CASTLING;
			AddMove(moves, move);
		}
	}
	if (position->st->castling_rights & QUEENSIDE_RIGHTS) {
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
		U64 path_bb = 0ULL;
		set_bit(path_bb, queenside_b_square);
		set_bit(path_bb, queenside_c_square);
		set_bit(path_bb, queenside_d_square);
		path_bb &= position->pieceBB[ANY];
		U64 attacks = 0ULL;
		attacks |= attackers_to_col(position, queenside_c_square, all_pieces, !position->turn);
		attacks |= attackers_to_col(position, queenside_d_square, all_pieces, !position->turn);
		if (attacks == 0 && path_bb == 0) {
			// castle kingside
			move = CreateMove(turn == WHITE ? e1 : e8, queenside_c_square);
			move |= CASTLING;
			AddMove(moves, move);
		}
	}
}



// Returns number of pieces attacking king
int PositionIsCheck(Position* position, Color turn) {
	// if already determined to be check return 1
	// this is same as checking blockers & square_bb(king_pos)
	// because positionischeck is only inteded to be called
	// after already calculating blockers
	if (position->st->is_check) {
		return 1;
	}
	//U64 blockers = position->st->blockers_for_king[turn];
	const U16 king_pos = position->king_squares[turn];
	//if (blockers & square_bb(king_pos)) {
	//	return 1;
	//}
	
	if (piece_attacks[KNIGHT][king_pos] & (position->pieceBB[KNIGHT] & position->colorBB[!turn])) {
		return 1;
	}
	// just pawn moves now
	if (PawnControlBB[!turn][king_pos] & Pieces(position, PAWN, !turn)) {
		return 1;
	}
	return 0;
	// non sliding pieces
	// U64 square_attackers = 0ULL;
	// U16 target = position->king_squares[turn];
	// square_attackers |= piece_attacks[KNIGHT][target] & (position->pieceBB[KNIGHT] & position->colorBB[!turn]);
	// square_attackers |= PawnControlBB[!turn][target] & Pieces(position, PAWN, !turn);
	// if (square_attackers != 0) {
	// 	return 1;
	// }
	// return 0;
	// 
	//return 0;
	//U64 square_attackers = 0ULL;
	//U64 enemies = position->colorBB[!turn];
	//U16 target = position->king_squares[turn];
	//square_attackers |= PawnControlBB[!turn][target] & Pieces(position, PAWN, !turn);
	//square_attackers |= piece_attacks[KNIGHT][target] & (position->pieceBB[KNIGHT] & enemies);
	//square_attackers |= attacks_bb(ROOK, target, position->pieceBB[ANY]) & (position->pieceBB[ROOK] & enemies);
	//square_attackers |= attacks_bb(BISHOP, target, position->pieceBB[ANY]) & (position->pieceBB[BISHOP] & enemies);
	//square_attackers |= attacks_bb(QUEEN, target, position->pieceBB[ANY]) & (position->pieceBB[QUEEN] & enemies);
	//// add king attacks next
	//square_attackers |= piece_attacks[KING][target] & position->pieceBB[KING] & enemies;

	//if (square_attackers == 0) {
	//	return 0;
	//}
	//if (more_than_one(square_attackers)) {
	//	return 2;
	//}
	//return 1;
}

inline U64 attackers_to_col(Position *pos, U16 target, U64 occupied, Color color) {
	U64 res = 0ULL;
	res |= PawnControlBB[color][target] & Pieces(pos, PAWN, color);
	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT] & pos->colorBB[color];
	res |= attacks_bb(ROOK, target, occupied) & pos->colorBB[color] & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
	res |= attacks_bb(BISHOP, target, occupied) & pos->colorBB[color] & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
	// add king attacks next
	res |= piece_attacks[KING][target] & pos->pieceBB[KING] & pos->colorBB[color];
	return res;
}


inline U64 attackers_to(Position *pos, U16 target, U64 occupied) {
	U64 res = 0ULL;
	res |= PawnControlBB[WHITE][target] & Pieces(pos, PAWN, WHITE);
	res |= PawnControlBB[BLACK][target] & Pieces(pos, PAWN, BLACK);
	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT];
	res |= attacks_bb(ROOK, target, occupied) & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
	res |= attacks_bb(BISHOP, target, occupied) & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
	// add king attacks next
	res |= piece_attacks[KING][target] & pos->pieceBB[KING];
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

int IsPseudoLegal(Position *position, U16 move) {
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	PieceType pt = PositionGetPiece(position, from);
	if (pt == ANY) {
		return 0;
	}
	Color color = PositionGetColor(position, from);
	if (PositionGetPiece(position, to) != ANY && PositionGetColor(position,to) == color) {
		return 0;
	}
	if (pt == PAWN) {
		int diff = abs(from - to);
		if (diff == 7 || diff == 9 || diff == 8 || diff == 16) {
			return 1;
		}
		return 1;
	}
	if (get_special_type(move) == CASTLING) {
		if (to == g1 || to == g8 || to == c1 || to == c8) {
			return 1;
		}
		return 0;
	}
	U64 attacks = piece_attacks[pt][from];
	if (!get_bit(attacks, to)) {
		return 0;
	}
	return 1;
}


inline int IsMoveLegal(Position* position, U16 move) {
	const U16 special = get_special_type(move);
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	// En passant is legal if king is not attacked after move is made (rare case so this is ok)
	if (special == EN_PASSANT) {
		const U16 king_sqr = position->king_squares[position->turn];
		// U64 occupancy = position->pieceBB[ANY];
		// U16 from = from_sqr(move);
		// U16 to = to_sqr(move);
		// U16 opp_square = from + ((to%8) > (from%8) ? +1 : -1);
		// pop_bit(occupancy, from);
		// pop_bit(occupancy, opp_square);
		// attackers_to(position, position->king_squares[position->turn], position->pieceBB[ANY] ^ ())
		// U64 occ = position->pieceBB[ANY];
		// set_bit(occ, to);
		// pop_bit(occ, from);
		// U16 capture_sqr;
		// if (to%8 > from%8) {
		// 	capture_sqr = from - 1;
		// } else {
		// 	capture_sqr = from-1;
		// }
		// pop_bit(occ, capture_sqr);
		// if ((attackers_to(position, king_sqr, occ) & position->colorBB[!position->turn]) != 0) {
		// 	return 0;
		// }
		PositionMakeMove(position, move);
		int is_check = 0;
		// if (get_bit(position->st->control[position->turn], king_sqr) != 0) {
		// 	is_check = 1;
		// }
		U64 blockers = CalculateBlockers(position, !position->turn);
		if (get_bit(blockers,king_sqr)) {
			is_check = 1;
		}
		PositionUnmakeMove(position);
		return !is_check;
	}

	// if (special == CASTLING) {
	// 	if (position->st->is_check) {
	// 		return 0;
	// 	}
	// 	U64 attacks = 0ULL;
	// 	U16 sqr1, sqr2;
	// 	if (to > from) {
	// 		sqr1 = from + 1;
	// 		sqr2 = from + 2;
	// 	}
	// 	else {
	// 		sqr1 = from - 1;
	// 		sqr2 = from - 2;
	// 	}
	// 	//return (position->st->control[!position->turn] & (square_bb(sqr1) | square_bb(sqr2))) == 0;
	// 	// cant move thru check
	// 	const U64 all_pieces = position->pieceBB[ANY];
	// 	attacks |= attackers_to(position, sqr1, all_pieces);
	// 	attacks |= attackers_to(position, sqr2, all_pieces);
	// 	attacks &= position->colorBB[!position->turn];
	// 	return attacks == 0;
	// }
	// if (square_bb(to_sqr(move)) & position->colorBB[position->turn]) {
	// 	return 0;
	// }
	// king move is legal if the destination square is undefended

	// Code here is for normal pieces
	// First see if king is in check. If they are, you can only make moves to capture pieces or block the check
	U16 king_square = position->king_squares[position->turn];
	if (from == king_square) {
		U64 square_attackers = attackers_to_col(position, to, position->pieceBB[ANY] ^ square_bb(king_square), !position->turn);
		return square_attackers == 0 ? 1 : 0;
	}

	if (position->st->is_check) {
		const U64 king_attackers = attackers_to_col(position, king_square, (position->pieceBB[ANY]), !position->turn);
		const int check_giver = lsb(king_attackers);
		// need to either be between check or capture the attacker
		if (to != check_giver && !get_bit(BetweenBB[king_square][check_giver], to)) {
			return 0;
		}
	}

	
	// piece is pinned. final test for it to be legal is whether or not it's moving along the axis of the king
	const U64 pinned_pieces = position->st->blockers_for_king[position->turn];
	if (get_bit(pinned_pieces, from) == 0) {
		return 1;
	}

	const U64 line = LineBB[from][king_square];
	if (get_bit(line, to)) {
		return 1;
	}
	return 0;
}


void PositionRemoveIllegalMoves(Position* position, Moves* moves) {
	for (int i = 0; i < moves->count; i++) {
		if (!IsMoveLegal(position, moves->moves[i])) {
			RemoveMove(moves, i);
			i--;
		}
	}
}


static inline U16 GetLeastValuablePiece(Position *pos, const U64 attackers, PieceType *type) {
	for (PieceType pt=PAWN; pt<=KING; pt++) {
		U64 subset = attackers & pos->pieceBB[pt];
		if (subset) {
			*type = pt;
			return lsb(subset);
		}
	}
	return SQUARE_NONE;
}


static U64 see_attackers_to(Position *pos, U16 target, U64 occupied, Color color, U64 color_bb) {
	U64 res = 0ULL;
	res |= PawnControlBB[color][target] & pos->pieceBB[PAWN] & color_bb;
	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT] & color_bb;
	res |= attacks_bb(ROOK, target, occupied) & (color_bb & pos->pieceBB[ROOK]);
	res |= attacks_bb(BISHOP, target, occupied) & (color_bb & pos->pieceBB[BISHOP]);
	res |= attacks_bb(QUEEN, target, occupied) & (color_bb & pos->pieceBB[QUEEN]);
	// add king attacks next
	res |= piece_attacks[KING][target] & pos->pieceBB[KING] & color_bb;
	return res;
}


// static eval doesn't work if you're capturing a piece greater than you...?
// TODO: fix this because it is broken!!! :D
int StaticExchangeEvaluation(Position *pos, U16 move, Color turn) {
	U16 sqr = to_sqr(move);
	U16 attacker_pos = from_sqr(move);
	// immediate attackers
	U64 xRayUpdate = pos->pieceBB[PAWN] | pos->pieceBB[BISHOP] | pos->pieceBB[ROOK] | pos->pieceBB[QUEEN];
	
	U64 occupancy = pos->pieceBB[ANY];
	U64 attackers[2];
	U64 color_bb[2] = {pos->colorBB[WHITE], pos->colorBB[BLACK]};

	attackers[WHITE] = see_attackers_to(pos, sqr, occupancy, WHITE, color_bb[WHITE]);
	attackers[BLACK] = see_attackers_to(pos, sqr, occupancy, BLACK, color_bb[BLACK]);

	int scores[32];
	int scores_index=0;
	scores[0] = get_piece_value(PositionGetPiece(pos, sqr));
	// undefended
	PieceType pt = PositionGetPiece(pos, from_sqr(move));
	// This is the piece currently on the square
	do {
		scores_index++;
		scores[scores_index] = get_piece_value(pt) - scores[scores_index-1];
		// if (MAX(-scores[scores_index-1], scores[scores_index]) < 0) {
		// 	break;
		// }
		pop_bit(occupancy, attacker_pos);
		pop_bit(color_bb[turn], attacker_pos);
		pop_bit(attackers[turn], attacker_pos);

		// if there could be x ray pieces behind it, update everything
		if (get_bit(xRayUpdate, attacker_pos)) {
			attackers[WHITE] = see_attackers_to(pos, sqr, occupancy, WHITE, color_bb[WHITE]);
			attackers[BLACK] = see_attackers_to(pos, sqr, occupancy, BLACK, color_bb[BLACK]);
		}
		turn = !turn;
		attacker_pos = GetLeastValuablePiece(pos, attackers[turn], &pt);
	} while (attacker_pos != SQUARE_NONE);
	while (--scores_index) {
		scores[scores_index-1] = -MAX(-scores[scores_index-1], scores[scores_index]);
	}
	// heres how it works:
	// iterative over every attacker of the piece. take with lowest value piece.
	// switch sides. continue.
	// when there are no attackers left, we have our final value
	// there can't be x ray pieces behind knight or king
	return scores[0];
}