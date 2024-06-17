#include "Zoborist.h"
#include "Magic.h"
#include <stdlib.h>
#include <time.h>
#include "xoshiro256plusplus.h"
#include <assert.h>

// reminder: need to subtract 1 when indexing because we don't
// need random hashing for ANY piece type
U64 random_pieces[12][64];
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
	// return ranval(&rand_state);
}

void ZHashInit() {
	raninit(&rand_state, 0xf83b873);
	// generate random number for every piece on every square
	for (PieceType pt = PAWN; pt <= KING; pt++) {
		for (Color color = WHITE; color <= BLACK; color++) {
			for (U16 sqr = a8; sqr <= h1; sqr++) {
				random_pieces[(pt - 1) + (color*6)][sqr] = rand_val();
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

U64 ZHash(Position* pos) {
	U64 hash = random_castling[pos->st->castling_rights];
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

U64 ZHashGetRand(PieceType pt, Color color, U16 sqr) {
#ifdef DEBUG
	if (pt == ANY) {
		printf("CRITICAL ERROR!!!!!");
		printf(" Piece %d of %d to %d is an illegal move!\n", pt, color, sqr);
		// assert(1==0);
		return 0ULL;
	}
#endif
	return random_pieces[(pt - 1) + (color * 6)][sqr];
}

U64 ZHashGetRandCastle(int castle_type) {
	return random_castling[castle_type];
}


U64 ZHashGetRandEnPassant(int file) {
	return random_en_passant_square[file];
}

U64 ZHashGetRandTurn() {
	return random_black_to_move;
}