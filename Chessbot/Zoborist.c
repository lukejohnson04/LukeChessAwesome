#include "Zoborist.h"
#include "Magic.h"



// reminder: need to subtract 1 when indexing because we don't
// need random hashing for ANY piece type
U64 random_pieces[12][64];
U64 random_castling[4];
U64 random_black_to_move;
U64 random_en_passant_square[8];


void ZHashInit() {
	// generate random number for every piece on every square
	for (PieceType pt = PAWN; pt <= KING; pt++) {
		for (Color color = WHITE; color <= BLACK; color++) {
			for (U16 sqr = a8; sqr <= h1; sqr++) {
				random_pieces[(pt - 1) + (color*6)][sqr] = gen_random_u64_number();
			}
		}
	}
	for (int i = 0; i < 4; i++) {
		random_castling[i] = gen_random_u64_number();
	}
	random_black_to_move = gen_random_u64_number();
	for (int file = 0; file <= 7; file++) {
		random_en_passant_square[file] = gen_random_u64_number();
	}
}


U64 ZHash(Position* pos) {
	U64 hash = 0ULL;
	// xor all pieces
	for (Color color = WHITE; color <= BLACK; color++) {
		for (PieceType pt = PAWN; pt <= KING; pt++) {
			U64 pieces = pos->pieceBB[pt] & pos->colorBB[color];
			while (pieces) {
				U16 sqr = pop_lsb(&pieces);
				hash ^= random_pieces[(pt - 1) + (color*6)][sqr];
			}
		}
	}
	
	// castling
	if (pos->castling_rights & WHITE_CASTLE_KINGSIDE) {
		hash ^= random_castling[0];
	} if (pos->castling_rights & WHITE_CASTLE_QUEENSIDE) {
		hash ^= random_castling[1];
	} if (pos->castling_rights & BLACK_CASTLE_KINGSIDE) {
		hash ^= random_castling[2];
	} if (pos->castling_rights & BLACK_CASTLE_QUEENSIDE) {
		hash ^= random_castling[3];
	}
	// side to move
	if (pos->turn == BLACK) {
		hash ^= random_black_to_move;
	}
	// en passant
	if (pos->en_passant_square) {
		int file = pos->en_passant_square % 8;
		hash ^= ZHashGetRandEnPassant(file);
	}
	return hash;
}

U64 ZHashApplyMove(Position *pos, U64 hash, U16 move) {
	// xor with the piece thats moving
	PieceType pt = PositionGetPiece(pos, from_sqr(move));
	hash ^= random_pieces[(pt - 1) + (pos->turn*6)][from_sqr(move)];
	hash ^= random_pieces[(pt - 1) + (pos->turn*6)][to_sqr(move)];
	// xor the piece that gets captured
	PieceType capture_type = PositionGetPiece(pos, to_sqr(move));
	if (capture_type) {
		hash ^= random_pieces[(capture_type - 1) + (!(pos->turn) * 6)][to_sqr(move)];
	}
	U16 special = get_special_type(move);
}


U64 ZHashGetRand(PieceType pt, Color color, U16 sqr) {
	if (pt == ANY) {
		printf("CRITICAL ERROR!!!!!");
		return 0ULL;
	}
	return random_pieces[(pt - 1) + (color * 6)][sqr];
}

U64 ZHashGetRandCastle(int castle_type) {
	int ind;
	if (castle_type == WHITE_CASTLE_KINGSIDE) {
		ind = 0;
	} else if (castle_type == WHITE_CASTLE_QUEENSIDE) {
		ind = 1;
	} else if (castle_type == BLACK_CASTLE_KINGSIDE) {
		ind = 2;
	} else if (castle_type == BLACK_CASTLE_QUEENSIDE) {
		ind = 3;
	}
	else {
		printf("Something terrible has occured!!!\n");
		return 0ULL;
	}
	return random_castling[ind];
}


U64 ZHashGetRandEnPassant(int file) {
	return random_en_passant_square[file];
}

U64 ZHashGetRandTurn() {
	return random_black_to_move;
}