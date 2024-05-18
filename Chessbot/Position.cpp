#pragma once
#include "Position.h"

const int directions[8] = {
	8, -8, -1, 1, 7, -7, 9, -9
};


#define CAPTURE_PAWN 1
#define CAPTURE_KNIGHT 2
#define CAPTURE_BISHOP 3
#define CAPTURE_ROOK 4
#define CAPTURE_QUEEN 5


const char startpos_fen[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";


template<Color turn>
void GenerateCastlingMoves(Position *position, Moves *moves);
template<Color turn>
static inline void GeneratePawnMoves(Position* position, Moves* moves, U64 target);
template<PieceType pt>
static inline void PositionGeneratePieceMoves(Position* position, Moves* moves, Color turn, U64 target);
template<Color turn>
static inline void PositionGenerateKingMoves(Position *position, Moves *moves, U64 target);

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
	printf("     Bitboard: %lu\n\n", bitboard);
}


static inline bool aligned(Square sq1, Square sq2) {
	return LineBB[sq1][sq2];
}

inline constexpr bool brute_force_aligned_check(Square sq1, Square sq2) {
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

inline bool aligned(Square s1, Square s2, Square s3) {
	return LineBB[s1][s2] & square_bb(s3);
}


void DebugMoves(Moves moves) {
	for (int i = 0; i < moves.count; i++) {
		output_move_str(moves.moves[i]);
		printf("\n");
	}
	printf("Legal moves: %d\n", moves.count);
}


static inline void PositionPutPiece(Position* pos, PieceType pt, Color color, Square sqr) {
	set_bit(pos->pieceBB[pt], sqr);
	set_bit(pos->pieceBB[ANY], sqr);
	set_bit(pos->colorBB[color], sqr);
	pos->board[sqr] = (pt | (color << 3));

	// if (pt == ANY) {
	// printf("ERROR!312323\n");
	// } if (pt == PAWN) {
	// pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, sqr);
	// }
	pos->st->hash ^= ZHashGetRand(pos->board[sqr], sqr);
	pos->piece_count[pt + color*7]++;
	pos->piece_count[color*7]++;
}

static inline void MovePiece(Position* pos, Square from, Square to) {
	U8 pc = pos->board[from];
	U64 move_bb = (square_bb(from) | square_bb(to));
	
	pos->pieceBB[ANY] ^= move_bb;
	pos->pieceBB[GetPieceType(pc)] ^= move_bb;
	pos->colorBB[GetPieceColor(pc)] ^= move_bb;
	pos->board[from] = ANY;
	pos->board[to] = pc;

	pos->st->hash ^= ZHashGetRand(pc, from);
	pos->st->hash ^= ZHashGetRand(pc, to);
}

static inline void RemovePiece(Position* pos, Square sqr) {
	U8 pc = pos->board[sqr];
	// if (pt == ANY) {
	// 	printf("ERROR!555923\n");
	// } else if (pt == KING) {
	// 	printf("Tried to remove king!!!\n");
	// 	DebugOutputPosition(pos);
	// 	output_move_str(pos->st->last_move);
	// 	printf("\n");

	// 	assert(0);
	// } if (pt == PAWN) {
	//	pos->st->hash_pawns ^= ZHashGetRand(PAWN, color, sqr);
	// }
	pop_bit(pos->pieceBB[GetPieceType(pc)], sqr);
	pop_bit(pos->colorBB[GetPieceColor(pc)], sqr);
	pop_bit(pos->pieceBB[ANY], sqr);
	pos->board[sqr] = ANY;
	// pop piece from hash
	pos->st->hash ^= ZHashGetRand(pc, sqr);
	pos->piece_count[pc]--;
	pos->piece_count[GetPieceColor(pc)*7]--;
}



void PositionSystemInit() {
	for (char rank = 0; rank < 8; rank++) {
		for (char file = 0; file < 8; file++) {

			char up = 7 - rank;
			char down = rank;
			char left = file;
			char right = 7 - file;

			Square sqr = rank * 8 + file;

			U8 num_squares_to_edge[8];
			num_squares_to_edge[0] = up;
			num_squares_to_edge[1] = down;
			num_squares_to_edge[2] = left;
			num_squares_to_edge[3] = right;
			num_squares_to_edge[4] = MIN(up, left);
			num_squares_to_edge[5] = MIN(down, right);
			num_squares_to_edge[6] = MIN(up, right);
			num_squares_to_edge[7] = MIN(down, left);

			// bishop
			// lazy for now lol this can be improved
			U64 bishop_att = 0ULL;
			for (int direction_ind = 4; direction_ind < 8; direction_ind++) {
				// loop to end of board
				int dist = num_squares_to_edge[direction_ind];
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
			if (!brute_force_aligned_check(sq1, sq2)) {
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
		}
	}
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
	printf("Hash: 0x%lu" PRIx64 "\n", pos->st->hash);
	printf("Pawn: 0x%lu" PRIx64 "\n", pos->st->hash_pawns);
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
	// memset(pos->states, 0, sizeof(PositionState) * Position::MAX_STATES);

	pos->turn = WHITE;
	pos->halfmove_clock = 0;
	pos->fullmove_counter = 0;
	
	pos->king_squares[0] = 0;
	pos->king_squares[1] = 0;

	*pos->st = {};
	pos->st->castling_rights = WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE | BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE;

	pos->ply=0;
}



void CalculateBlockersAndCheckers(Position* pos, Color color) {
	U64 &blockers = pos->st->blockers_for_king[color];
	blockers = 0ULL;
	
	Square king_pos = pos->king_squares[color];
	U64 enemies = pos->colorBB[!color];
	
	// const U64 rook_attacks = piece_attacks[ROOK][king_pos] & enemies & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
	// const U64 bishop_attacks = piece_attacks[BISHOP][king_pos] & enemies & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
	// U64 attacks = rook_attacks | bishop_attacks;
	//rook_attacks &= (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]) & enemies;
	U64 attackers = enemies;
	while (attackers) {
		Square sqr = pop_lsb(attackers);
		PieceType pt = GetPieceType(pos->board[sqr]);

		U64 attacks = piece_attacks[pt][sqr];
		if (!get_bit(attacks,king_pos)) {
			continue;
		}

		U64	pieces_between = BetweenBB[sqr][king_pos] & pos->pieceBB[ANY];
		// if attack piece is hugging king its definitely check
		// 1. raw check
		if (!pieces_between) {
			set_bit(pos->st->checkers, sqr);
			continue;
		} else if (more_than_one(pieces_between)) {
			continue;
		} else if (pieces_between & enemies) {
			continue;
		}

		set_bit(blockers, lsb(pieces_between));
	}

	// pos->st->checkers |= (piece_attacks[KNIGHT][king_pos] & (pos->pieceBB[KNIGHT] & pos->colorBB[!color]));
	pos->st->checkers |= (PawnControlBB[!color][king_pos] & Pieces(pos, PAWN, !color));
}

template<Color turn>
static inline void CalculateControlSquares(Position *pos) {
	pos->st->control[turn] = 0ULL;
	pos->st->control_through_king[turn] = 0ULL;

	const U64 color_bb = pos->colorBB[turn];
	const U64 pawns = pos->pieceBB[PAWN] & color_bb;

	U64 pieces = color_bb ^ pawns;

	U64 occupancy_through_king = pos->pieceBB[ANY];
	pop_bit(occupancy_through_king,pos->king_squares[!turn]);

	while (pieces) {
		Square square = pop_lsb(pieces);
		PieceType pt = PositionGetPiece(pos, square);
		pos->st->control[turn] |= attacks_bb(pt, square, pos->pieceBB[ANY]);
		pos->st->control_through_king[turn] |= attacks_bb(pt, square, occupancy_through_king);
	}
	// control
	constexpr Direction up_left 	= turn == WHITE ? NORTH_WEST : SOUTH_EAST;
	constexpr Direction up_right 	= turn == WHITE ? NORTH_EAST : SOUTH_WEST;
	U64 pawn_control = shift(pawns, up_left) | shift(pawns, up_right);

	pos->st->control[turn] |= pawn_control;
	pos->st->control_through_king[turn] |= pawn_control;
}

// template<Color turn>
// inline U64 PositionGetControlBB(Position *position) {
// 	// if already generated, return it
// 	if (!position->st->flag_generated_control[turn]) {
// 		assert(1 == 0);
// 		// position->st->control[turn] = CalculateControlSquares<turn>(position);
// 		// 
// 		// position->st->flag_generated_control[turn] = 1;
// 	}
// 	// otherwise generate it and return it
// 	return position->st->control[turn];
// }

// void RecalculateControlSquares(Position *pos) {
// 	const U64 pawns = pos->pieceBB[PAWN];
// 	U64 pieces = pos->pieceBB[ANY] ^ pawns;
// 	while (pieces) {
// 		Square square = pop_lsb(pieces);
// 		PieceType pt = PositionGetPiece(pos, square);
// 		Color p_color = PositionGetColor(pos, square);
// 		pos->st->control[p_color] |= attacks_bb(pt, square, pos->pieceBB[ANY]);
// 	}
// 	const U64 white_pawns = pawns & pos->colorBB[WHITE];
// 	const U64 black_pawns = pawns & pos->colorBB[BLACK];
// 	// control
// 	pos->st->control[WHITE] |= ((white_pawns >> 8) & not_a_file) >> 1;
// 	pos->st->control[WHITE] |= ((white_pawns >> 8) & not_h_file) << 1;
// 	pos->st->control[BLACK] |= ((black_pawns << 8) & not_a_file) >> 1;
// 	pos->st->control[BLACK] |= ((black_pawns << 8) & not_h_file) << 1;
// }


constexpr static inline void NegateCastling(PositionState *state, Color turn) {
	if (turn == WHITE) {
		state->castling_rights &= ~(WHITE_CASTLE_KINGSIDE | WHITE_CASTLE_QUEENSIDE);
	} else {
		state->castling_rights &= ~(BLACK_CASTLE_KINGSIDE | BLACK_CASTLE_QUEENSIDE);
	}
}

static constexpr inline PieceType promotion_type_to_pt(U16 promotion_type) {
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

inline void PositionSwitchTurn(Position *pos) {
	pos->turn = !pos->turn;
	pos->st->hash ^= ZHashGetRandTurn();
}

inline void PositionMakeNullMove(Position* pos) {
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
	pos->st->last_move = MOVE_NULL;
	pos->st->static_eval = prev_static_eval == EVAL_NONE ? EVAL_NONE : -prev_static_eval;

	PositionSwitchTurn(pos);
	CalculateBlockersAndCheckers(pos, pos->turn);

	pos->ply++;
}


inline void PositionUnmakeNullMove(Position* pos) {
	PositionSwitchTurn(pos);
	pos->st--;
	pos->ply--;
	// if (pos->st->en_passant_square) {
	// 	pos->st->hash ^= ZHashGetRandEnPassant(pos->st->en_passant_square);
	// }
}

void PositionMakeMove(Position* pos, U16 move) {
	Square from = from_sqr(move);
	Square to = to_sqr(move);
	U16 special_type = get_special_type(move);

	pos->st++;
	*pos->st = {};
	// copy old hash over as a starting point
	pos->st->hash = 		(pos->st-1)->hash;
	pos->st->hash_pawns = 	(pos->st-1)->hash_pawns;

	pos->st->castling_rights = (pos->st-1)->castling_rights;
	pos->st->castled = (pos->st-1)->castled;
	pos->st->last_move = move;

	// xor out old
	pos->st->hash ^= ZHashGetRandCastle(pos->st->castling_rights);
	const Square prev_ep_square = (pos->st-1)->en_passant_square;
	if (prev_ep_square) {
		pos->st->hash ^= ZHashGetRandEnPassant(prev_ep_square % 8);
	}

	if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) && (from == h1 || to == h1)) {
		pos->st->castling_rights ^= WHITE_CASTLE_KINGSIDE;
	} else if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) && (from == h8 || to == h8)) {
		pos->st->castling_rights ^= BLACK_CASTLE_KINGSIDE;
	} else if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) && (from == a1 || to == a1)) {
		pos->st->castling_rights ^= WHITE_CASTLE_QUEENSIDE;
	} else if ((pos->st->castling_rights & BLACK_CASTLE_QUEENSIDE) && (from == a8 || to == a8)) {
		pos->st->castling_rights ^= BLACK_CASTLE_QUEENSIDE;
	}

	Color color = pos->turn;
	// captures
	if (pos->board[to] != ANY) {
		pos->st->captured = 1;
		pos->st->captured_piece = PositionGetPiece(pos, to);
		RemovePiece(pos, to);
	}
	
	if (special_type == EN_PASSANT) {

		Square capture_sqr = prev_ep_square;
		if (color == WHITE) {
			capture_sqr += 8;
		} else {
			capture_sqr -= 8;
		}
		pos->st->captured = 1;
		pos->st->captured_piece = PAWN;
		RemovePiece(pos, capture_sqr);
		MovePiece(pos, from, to);
	} else if (special_type == SPECIAL_TYPE_NONE) {
		PieceType pt = PositionGetPiece(pos, from);
		MovePiece(pos, from, to);
		// en passant square
		if (pt == PAWN) {
			if (abs(from - to) == 16) {
				Square sqr = to + (color == WHITE ? 8 : -8);
				pos->st->en_passant_square = sqr;
				pos->st->hash ^= ZHashGetRandEnPassant(sqr % 8);
			}
		} else if (pt == KING) {
			pos->king_squares[color] = to;
			NegateCastling(pos->st,color);
		}
	} else if (special_type == CASTLING) {
		if (to == g1 || to == g8) {
			MovePiece(pos, to+1, to-1);
		} else {
			MovePiece(pos, to - 2, to + 1);
		}

		NegateCastling(pos->st, pos->turn);
		pos->st->castled |= (color == WHITE) ? WHITE_CASTLED : BLACK_CASTLED;
		pos->king_squares[color] = to;
		MovePiece(pos, from, to);
	} else if (special_type == PROMOTION) {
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
		} else {
			printf("Massive error!\n");
		}
		PositionPutPiece(pos, new_pt, color, to);
	}


	PositionSwitchTurn(pos);
	pos->st->last_move = move;
	
	pos->st->king_squares[0] = pos->king_squares[0];
	pos->st->king_squares[1] = pos->king_squares[1];

	// xor in new
	pos->st->hash ^= ZHashGetRandCastle(pos->st->castling_rights);
	//RecalculateTotalBitmasks(pos);
	// note: calculate blockers also calculates if the position is check
	CalculateBlockersAndCheckers(pos, pos->turn);

	if (pos->turn == WHITE) {
		CalculateControlSquares<BLACK>(pos);
	} else {
		CalculateControlSquares<WHITE>(pos);
	}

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
		Square capture_square = to_sqr(move);
		if (special == EN_PASSANT) {
			capture_square += pos->turn == WHITE ? 8 : -8;
		}
		PositionPutPiece(pos, undo_state.captured_piece, !pos->turn, capture_square);
	} if (special == CASTLING) {
		Square to = to_sqr(move);
		// move rook back, update castling rights
		if (to == g1 || to == g8) {
			MovePiece(pos, to-1, to+1);
		} else {
			MovePiece(pos, to+1, to-2);
		}
	}
	// reset to prev castling rights
	// if (undo_state.en_passant_square) {
	// 	pos->st->hash ^= ZHashGetRandEnPassant(undo_state.en_passant_square % 8);
	// } if (pos->st->en_passant_square) {
	// 	pos->st->hash ^= ZHashGetRandEnPassant(pos->st->en_passant_square % 8);
	// }

	pos->king_squares[0] = pos->st->king_squares[0];
	pos->king_squares[1] = pos->st->king_squares[1];
	pos->st->hash = old_hash;
	pos->st->hash_pawns = old_hash_pawns;
	
	pos->ply--;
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


void PositionLoadFen(Position *pos, const char* fen, PositionState *n_state) {
	pos->st = n_state;
	PositionInit(pos);
	Square sqr = a8;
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
	pos->st->king_squares[0] = pos->king_squares[0];
	pos->st->king_squares[1] = pos->king_squares[1];

	RecalculateTotalBitmasks(pos);

	pos->st->castled = 0;
	pos->st->hash = ZHash(pos);
	
	// this function is NOT up to date
	CalculateControlSquares<WHITE>(pos);
	CalculateControlSquares<BLACK>(pos);

	CalculateBlockersAndCheckers(pos, WHITE);
	CalculateBlockersAndCheckers(pos, BLACK);
}



//static inline void GenerateMoves(Position* position, U16 sqr, PieceType pt, Color turn) {
//
//}

// template<Color turn>
// Moves PositionGenerateEvasions(Position* position) {
// 	constexpr Color them = !turn;
// 	Moves moves;
// 	moves.count = 0;

// 	const U64 occupancy = position->pieceBB[ANY];
// 	U64 poss_squares = ~position->colorBB[turn];

// 	Square king_pos = position->king_squares[turn];
// 	const U64 king_bb = square_bb(king_pos);

// 	const U64 controlled = position->st->control_through_king[them];
	
// 	const U64 enemies = position->colorBB[them];
// 	//PositionGenerateKingMoves(position, &moves, position->turn, poss_squares);
// 	// king captures and evasions
// 	{
// 		U64 king_moves = piece_attacks[KING][king_pos] & poss_squares;
// 		while (king_moves) {
// 			Square target = pop_lsb(king_moves);
// 			if (get_bit(controlled, target) == 0ULL) {
// 				AddMove(&moves, CreateMove(king_pos, target));
// 			}
// 		}
// 	}
// 	// only generate blocks and captures
// 	// capture
// 	poss_squares = position->st->checkers | BetweenBB[king_pos][lsb(position->st->checkers)];

// 	// pawn moves
// 	// Currently doesnt check for pins

// 	const int start_ind = moves.count;
// 	GeneratePawnMoves<turn,MOVE_TYPE_EVASION>(position, &moves, poss_squares);
	
// 	for (int ind=start_ind; ind<moves.count; ind++) {
// 		if (!IsMoveLegal(position, moves.moves[ind])) {
// 			RemoveMove(&moves, ind);
// 			ind--;
// 		}
// 	}
// 	PositionGeneratePieceMoves<KNIGHT,turn>(position, &moves, poss_squares);
// 	PositionGeneratePieceMoves<BISHOP,turn>(position, &moves, poss_squares);
// 	PositionGeneratePieceMoves<ROOK,turn>(position, &moves, poss_squares);
// 	PositionGeneratePieceMoves<QUEEN,turn>(position, &moves, poss_squares);
// 	return moves;
// }

template<PieceType pt>
static inline void PositionGeneratePieceMoves(Position* position, Moves* moves, U64 target) {
	Color turn = position->turn;
	U64 bb = position->pieceBB[pt] & position->colorBB[turn];
	while (bb) {
		Square piece_pos = pop_lsb(bb);
		U64 attacks;
		if constexpr (pt == KNIGHT) {
			attacks = piece_attacks[KNIGHT][piece_pos] & target;
		} else {
			attacks = attacks_bb<pt>(piece_pos, position->pieceBB[ANY]) & target;
		}

		while (attacks) {
			moves->moves[moves->count++] = CreateMove(piece_pos, pop_lsb(attacks));
		}
	}
}

template<Color turn>
static inline void PositionGenerateKingMoves(Position *position, Moves *moves, U64 target) {
	const Square king_sqr = position->st->king_squares[turn];
	U64 attacks = piece_attacks[KING][king_sqr] & target;

	while (attacks) {
		moves->moves[moves->count++] = CreateMove(king_sqr, pop_lsb(attacks));
	}
}


template<Color turn>
Moves PositionGenerateLegalMoves(Position *position) {
	Moves moves = position->st->checkers ? PositionGenerateMoves<MOVE_TYPE_EVASION>(position) : PositionGenerateMoves<MOVE_TYPE_NORMAL>(position);

	U64 pinned_pieces = position->st->blockers_for_king[turn];
	
	Square king_sqr = position->st->king_squares[turn];

	for (int ind=0; ind<moves.count; ) {
		// only check if the move is legal if its
		// 1. pinned
		// 2. en passant
		// 3. king move
		const U16 &move = moves.moves[ind];
		const Square from = from_sqr(move);
		if ((get_bit(pinned_pieces,from) || get_special_type(move) == EN_PASSANT || (get_special_type(move) != CASTLING && from == king_sqr)) && !IsMoveLegal(position,move)) {
			moves.count--;
			moves.moves[ind] = moves.moves[moves.count];
		} else {
			ind++;
		}
	}
	return moves;
}

template<MoveType type>
Moves PositionGenerateMoves(Position *pos) {
	Color turn = pos->turn;
	Color them = !turn;

	Moves moves;
	moves.count = 0;

	const Square king_sqr = pos->king_squares[turn];

	// this handles every single case except double check
	if (type != MOVE_TYPE_EVASION || !more_than_one(pos->st->checkers)) {
		U64 target;
		if constexpr (type == MOVE_TYPE_EVASION) {
			target = BetweenBB[king_sqr][lsb(pos->st->checkers)];
			set_bit(target,lsb(pos->st->checkers));
		} else {
			target = ~pos->colorBB[turn];
		}

		if (turn == WHITE) {
			GeneratePawnMoves<WHITE,type>(pos, &moves, target);
		} else {
			GeneratePawnMoves<BLACK,type>(pos, &moves, target);
		}
		PositionGeneratePieceMoves<KNIGHT>(pos, &moves, target);
		PositionGeneratePieceMoves<QUEEN>(pos, &moves, target);
		PositionGeneratePieceMoves<BISHOP>(pos, &moves, target);
		PositionGeneratePieceMoves<ROOK>(pos, &moves, target);
	}
	
	// king moves
	// TODO: speed this up so it only generates legal king moves
	U64 king_att = piece_attacks[KING][king_sqr] & ~pos->colorBB[turn];
	while (king_att) {
		moves.moves[moves.count++] = CreateMove(king_sqr, pop_lsb(king_att));
	}

	if constexpr (type != MOVE_TYPE_EVASION) {
		// generate castling moves
		// castling generation is prolly broken asf lol
		if (turn == WHITE) {
			GenerateCastlingMoves<WHITE>(pos, &moves);
		} else {
			GenerateCastlingMoves<BLACK>(pos, &moves);
		}
	}

	return moves;
}

// static inline int friendly_piece_on_square(Position* position, Square target_square, Color turn) {
// 	if (position->colorBB[turn] & square_bb(target_square)) {
// 		return 1;
// 	}
// 	return 0;
// }

// static inline int enemy_piece_on_square(Position* position, Square target_square, Color turn) {
// 	return friendly_piece_on_square(position, target_square, turn == WHITE ? BLACK : WHITE);
// }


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


template<Color turn, MoveType type>
inline void GeneratePawnMoves(Position* position, Moves* moves, U64 target) {
	constexpr U64 PRank7BB = turn == WHITE ? Rank7BB : Rank2BB;
	constexpr U64 PRank3BB = turn == WHITE ? Rank3BB : Rank6BB;

	constexpr Direction Up = turn == WHITE ? NORTH : SOUTH;
	constexpr Direction UpLeft = turn == WHITE ? NORTH_WEST : SOUTH_WEST;
	constexpr Direction UpRight = turn == WHITE ? NORTH_EAST : SOUTH_EAST;

	U64 pawns_not_on_7 = position->pieceBB[PAWN] & position->colorBB[turn] & (~PRank7BB);
	U64 pawns_on_7 = position->pieceBB[PAWN] & position->colorBB[turn] & PRank7BB;

	U64 enemies = position->colorBB[!turn];
	U64 free_spaces = ~(position->pieceBB[ANY]);

	{
		// 1. Directly forward move
		U64 forward_1 = shift(pawns_not_on_7,Up) & free_spaces;
		U64 forward_2 = shift(forward_1 & PRank3BB,Up) & free_spaces;

		if constexpr (type == MOVE_TYPE_EVASION) {
			forward_1 &= target;
			forward_2 &= target;
		}
		
		while (forward_1) {
			Square to = pop_lsb(forward_1);
			moves->moves[moves->count++] = CreateMove(to + Up, to);
		}

		// 2. Double pawn move
		while (forward_2) {
			Square to = pop_lsb(forward_2);
			moves->moves[moves->count++] = CreateMove(to + Up + Up, to);
		}
	}

	// 3. captures and en passant
	if constexpr (type == MOVE_TYPE_CAPTURE || type == MOVE_TYPE_NORMAL || type == MOVE_TYPE_EVASION) {
		U64 capture_1 = shift(pawns_not_on_7,UpLeft);
		U64 capture_2 = shift(pawns_not_on_7,UpRight);

		if constexpr (type == MOVE_TYPE_EVASION) {
			capture_1 &= position->st->checkers & target;
			capture_2 &= position->st->checkers & target;
		} else if constexpr (type == MOVE_TYPE_NORMAL) {
			capture_1 &= enemies;
			capture_2 &= enemies;
		}

		while (capture_1) {
			Square to = pop_lsb(capture_1);
			moves->moves[moves->count++] = CreateMove(to + UpLeft, to);
		}
		while (capture_2) {
			Square to = pop_lsb(capture_2);
			moves->moves[moves->count++] = CreateMove(to + UpRight, to);
		}

		if (position->st->en_passant_square) {
			U64 ep_capture_bb = pawns_not_on_7 & PawnControlBB[turn][position->st->en_passant_square];
			while (ep_capture_bb) {
				Square pos = pop_lsb(ep_capture_bb);
				moves->moves[moves->count++] = CreateMove(pos, position->st->en_passant_square) | EN_PASSANT;
			}
		}
	}

	// 4. promotions
	if (pawns_on_7) {
		U64 promotions;
		if constexpr (turn == WHITE) {
			promotions = (pawns_on_7 >> 8);
		} else {
			promotions = (pawns_on_7 << 8);
		}
		U64 promotions_left = ((promotions & not_a_file) >> 1) & enemies & target;
		U64 promotions_right = ((promotions & not_h_file) << 1) & enemies & target;
		promotions &= free_spaces & target;
		//position->st->control[turn] |= promotions_right | promotions_left;
		while (promotions) {
			Square to = pop_lsb(promotions);
			U16 move = CreateMove(to + (turn == WHITE ? 8 : -8), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
		while (promotions_left) {
			Square to = pop_lsb(promotions_left);
			U16 move = CreateMove(to + (turn == WHITE ? 9 : -7), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
		while (promotions_right) {
			Square to = pop_lsb(promotions_right);
			U16 move = CreateMove(to + (turn == WHITE ? 7 : -9), to);
			GenerateAndAppendPawnPromotions(move, moves);
		}
	}
}


// castling
// this should be easy to only generate legal ones
template<Color turn>
void GenerateCastlingMoves(Position *position, Moves *moves) {
	// assumes position isn't check
	// kingside
	constexpr Color them = !turn;
	constexpr int KINGSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_KINGSIDE : BLACK_CASTLE_KINGSIDE;
	constexpr int QUEENSIDE_RIGHTS = turn == WHITE ? WHITE_CASTLE_QUEENSIDE : BLACK_CASTLE_QUEENSIDE;
	constexpr Square castle_start_square = turn == WHITE ? e1 : e8;

	U16 move;

	if (position->st->castling_rights & KINGSIDE_RIGHTS) {
		constexpr Square kingside_g_square = turn == WHITE ? g1 : g8;
		constexpr U64 path = turn == WHITE ? castle_path_white_kingside : castle_path_black_kingside;
		U64 enemy_control = position->st->control[them];

		if (!(enemy_control & path) && !(path & position->pieceBB[ANY])) {
			// castle kingside
			move = CreateMove(castle_start_square, kingside_g_square);
			move |= CASTLING;
			AddMove(moves, move);
		}
	}
	if (position->st->castling_rights & QUEENSIDE_RIGHTS) {
		constexpr Square queenside_c_square = turn == WHITE ? c1 : c8;
		constexpr U64 clearance_path = turn == WHITE ? castle_path_white_queenside : castle_path_black_queenside;
		constexpr U64 control_path = clearance_path ^ (turn == WHITE ? square_bb(b1) : square_bb(b8));

		// TODO: store this bb somewhere so you don't have to rebuild it everytime
		// even just make it constant
		const U64 enemy_control = position->st->control[them];
		if (!(enemy_control & control_path) && !(clearance_path & position->pieceBB[ANY])) {
			// castle kingside
			move = CreateMove(castle_start_square, queenside_c_square);
			move |= CASTLING;
			AddMove(moves, move);
		}
	}
}


// Returns number of pieces attacking king
// int PositionIsCheck(Position* position, Color turn) {
// 	const Color them = !turn;
// 	// if already determined to be check return 1
// 	// this is same as checking blockers & square_bb(king_pos)
// 	// because positionischeck is only inteded to be called
// 	// after already calculating blockers
// 	if (position->st->is_check) {
// 		return 1;
// 	}
// 	//U64 blockers = position->st->blockers_for_king[turn];
// 	const Square king_pos = position->king_squares[turn];
// 	//if (blockers & square_bb(king_pos)) {
// 	//	return 1;
// 	//}
	
// 	if (piece_attacks[KNIGHT][king_pos] & (position->pieceBB[KNIGHT] & position->colorBB[them])) {
// 		return 1;
// 	}
// 	// just pawn moves now
// 	if (PawnControlBB[them][king_pos] & Pieces(position, PAWN, them)) {
// 		return 1;
// 	}
// 	return 0;
// }

// inline U64 attackers_to_col(Position *pos, Square target, U64 occupied, Color color) {
// 	U64 res = 0ULL;
// 	res |= PawnControlBB[color][target] & Pieces(pos, PAWN, color);
// 	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT];
// 	res |= attacks_bb<ROOK>(target, occupied) & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
// 	res |= attacks_bb<BISHOP>(target, occupied) & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
// 	// add king attacks next
// 	res |= piece_attacks[KING][target] & pos->pieceBB[KING];
// 	res &= pos->colorBB[color];
// 	return res;
// }


// inline U64 attackers_to(Position *pos, Square target, U64 occupied) {
// 	U64 res = 0ULL;
// 	res |= PawnControlBB[WHITE][target] & Pieces(pos, PAWN, WHITE);
// 	res |= PawnControlBB[BLACK][target] & Pieces(pos, PAWN, BLACK);
// 	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT];
// 	res |= attacks_bb<ROOK>(target, occupied) & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
// 	res |= attacks_bb<BISHOP>(target, occupied) & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
// 	// add king attacks next
// 	res |= piece_attacks[KING][target] & pos->pieceBB[KING];
// 	return res;
// }


int IsPseudoLegal(Position *position, U16 move) {
	Square from = from_sqr(move);
	Square to = to_sqr(move);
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


static inline int IsMoveLegal(Position* position, U16 move) {
	// only used for pawns right now lol
	const U16 special = get_special_type(move);
	Square from = from_sqr(move);
	Square to = to_sqr(move);

	const Color turn = position->turn;
	const Color them = !turn;
	const Square king_sqr = position->king_squares[turn];

	// En passant is legal if king is not attacked after move is made (rare case so this is ok)
	if (special == EN_PASSANT) {
		U64 occupied = position->pieceBB[ANY];
		pop_bit(occupied, from);
		set_bit(occupied, to);
		pop_bit(occupied, to + (position->turn == WHITE ? NORTH : SOUTH));

		return !(attacks_bb<ROOK>(king_sqr, occupied) & (position->colorBB[them] & (position->pieceBB[QUEEN] | position->pieceBB[ROOK]))) &&
				!(attacks_bb<BISHOP>(king_sqr, occupied) & (position->colorBB[them] & (position->pieceBB[QUEEN] | position->pieceBB[BISHOP])));
	}

	// Code here is for normal pieces
	// First see if king is in check. If they are, you can only make moves to capture pieces or block the check
	if (from == king_sqr) {
		return get_bit(position->st->control_through_king[them],to) ? 0 : 1;
	}
	
	// piece is pinned. final test for it to be legal is whether or not it's moving along the axis of the king
	const U64 pinned_pieces = position->st->blockers_for_king[turn];
	return get_bit(pinned_pieces, from) == 0 || aligned(from,to,king_sqr);
}


// void PositionRemoveIllegalMoves(Position* position, Moves* moves) {
// 	for (int i = 0; i < moves->count; i++) {
// 		if (!IsMoveLegal(position, moves->moves[i])) {
// 			RemoveMove(moves, i);
// 			// output_move_str(moves->moves[i]);
// 			// DebugOutputPosition(position);
// 			i--;
// 		}
// 	}
// }


static inline Square GetLeastValuablePiece(Position *pos, const U64 attackers, PieceType *type) {
	for (PieceType pt=PAWN; pt<=KING; pt++) {
		U64 subset = attackers & pos->pieceBB[pt];
		if (subset) {
			*type = pt;
			return lsb(subset);
		}
	}
	return SQUARE_NONE;
}


static inline U64 see_attackers_to(Position *pos, Square target, U64 occupied, Color color, U64 color_bb) {
	U64 res = 0ULL;
	res |= PawnControlBB[color][target] & pos->pieceBB[PAWN] & color_bb;
	res |= piece_attacks[KNIGHT][target] & pos->pieceBB[KNIGHT] & color_bb;
	res |= attacks_bb<ROOK>(target, occupied) & color_bb & (pos->pieceBB[ROOK] | pos->pieceBB[QUEEN]);
	res |= attacks_bb<BISHOP>(target, occupied) & color_bb & (pos->pieceBB[BISHOP] | pos->pieceBB[QUEEN]);
	// add king attacks next
	res |= piece_attacks[KING][target] & pos->pieceBB[KING] & color_bb;
	return res;
}

