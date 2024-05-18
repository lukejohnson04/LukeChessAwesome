#include "Zoborist.h"
#include "xoshiro256plusplus.cpp"


// reminder: need to subtract 1 when indexing because we don't
// need random hashing for ANY piece type
U64 new_piece_db[16][64];
U64 random_pieces[16][64];
U64 random_castling[16];
U64 random_black_to_move;
U64 random_en_passant_square[8];


typedef struct ranctx { U64 a; U64 b; U64 c; U64 d; } ranctx;

static ranctx rand_state;

#define rot(x,k) (((x)<<(k))|((x)>>(64-(k))))
U64 ranval( ranctx *x ) {
    U64 e = x->a - rot(x->b, 7);
    x->a = x->b ^ rot(x->c, 13);
    x->b = x->c + rot(x->d, 37);
    x->c = x->d + e;
    x->d = e + x->a;
    return x->d;
}


void raninit( ranctx *x, U64 seed ) {
    U64 i;
    x->a = 0xf1ea5eed, x->b = x->c = x->d = seed;
    for (i=0; i<20; ++i) {
        (void)ranval(x);
    }
}


static U64 rand_val() {
	return Xoshiro256GetRand();
	//return ranval(&rand_state);
}

static inline U64 ZHashGetRandEnPassant(int file);

void ZHashInit() {

	raninit(&rand_state, 0xf83b873);
	// generate random number for every piece on every square
	for (PieceType pt = PAWN; pt <= KING; pt++) {
		for (U8 color = WHITE; color <= BLACK; color++) {
			for (Square sqr = a8; sqr <= h1; sqr++) {
				U64 val = rand_val();
				new_piece_db[pt | (color << 3)][sqr] = val;
				random_pieces[pt + (color*8)][sqr] = val;
			}
		}
	}
	for (int i = 0; i < 16; i++) {
		random_castling[i] = rand_val();
	}
	random_black_to_move = rand_val();
	for (int file = 0; file <= 7; file++) {
		random_en_passant_square[file] = rand_val();
	}
}


static inline U64 ZHash(Position* pos) {
	U64 hash = 0ULL;
	// xor all pieces
	for (U8 color = WHITE; color <= BLACK; color++) {
		for (U8 pt = PAWN; pt <= KING; pt++) {
			U64 pieces = pos->pieceBB[pt] & pos->colorBB[color];
			while (pieces) {
				int sqr = pop_lsb(pieces);
				hash ^= random_pieces[pt + (color*8)][sqr];
			}
		}
	}
	
	// castling
	hash ^= random_castling[pos->st->castling_rights];
	// side to move
	if (pos->turn == BLACK) {
		hash ^= random_black_to_move;
	}
	// en passant
	if (pos->st->en_passant_square) {
		int file = pos->st->en_passant_square % 8;
		hash ^= ZHashGetRandEnPassant(file);
	}
	return hash;
}

// TODO:
// make it so you can get the hash value with just the raw piece stored in the board
// and without extracting piece type OR color
static inline U64 ZHashGetRand(U8 piece, Square sqr) {
	// if (pt == ANY) {
	// 	printf("CRITICAL ERROR!!!!!");
	// 	printf(" Piece %d of %d to %d is an illegal move!\n", pt, color, sqr);
	// 	return 0ULL;
	// }
	return new_piece_db[piece][sqr];
}


static inline U64 ZHashGetRand(PieceType pt, Color color, Square sqr) {
	// if (pt == ANY) {
	// 	printf("CRITICAL ERROR!!!!!");
	// 	printf(" Piece %d of %d to %d is an illegal move!\n", pt, color, sqr);
	// 	return 0ULL;
	// }
	return random_pieces[pt + color * 8][sqr];
}

static inline U64 ZHashGetRandCastle(int castle_type) {
	return random_castling[castle_type];
}


static inline U64 ZHashGetRandEnPassant(int file) {
	return random_en_passant_square[file];
}

static inline U64 ZHashGetRandTurn() {
	return random_black_to_move;
}