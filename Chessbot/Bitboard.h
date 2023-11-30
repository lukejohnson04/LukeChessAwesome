#pragma once
#include <stdint.h>
#include <stdio.h>

#define U64 unsigned long long
#define U16 uint16_t

#define FileABB (U64)0x0101010101010101ULL
#define FileBBB (FileABB << 1)
#define FileCBB (FileABB << 2)
#define FileDBB (FileABB << 3)
#define FileEBB (FileABB << 4)
#define FileFBB (FileABB << 5)
#define FileGBB (FileABB << 6)
#define FileHBB (FileABB << 7)

#define Rank8BB (U64)0xFF
#define Rank7BB (Rank8BB << (1*8))
#define Rank6BB (Rank8BB << (2*8))
#define Rank5BB (Rank8BB << (3*8))
#define Rank4BB (Rank8BB << (4*8))
#define Rank3BB (Rank8BB << (5*8))
#define Rank2BB (Rank8BB << (6*8))
#define Rank1BB (Rank8BB << (7*8))

#define rankBB(num) (Rank8BB << (num*8))
#define fileBB(num) (FileABB << (num))



enum {
	a8, b8, c8, d8, e8, f8, g8, h8,
	a7, b7, c7, d7, e7, f7, g7, h7,
	a6, b6, c6, d6, e6, f6, g6, h6,
	a5, b5, c5, d5, e5, f5, g5, h5,
	a4, b4, c4, d4, e4, f4, g4, h4,
	a3, b3, c3, d3, e3, f3, g3, h3,
	a2, b2, c2, d2, e2, f2, g2, h2,
	a1, b1, c1, d1, e1, f1, g1, h1,

};


#define set_bit(bitboard, square) (bitboard |= (1ULL << (square)))
#define get_bit(bitboard, square) (bitboard & (1ULL << (square)))
#define pop_bit(bitboard, square) (get_bit(bitboard, square) ? bitboard ^= (1ULL << (square)) : 0)
#define square_bb(square) (1ULL << (square))
// handy trick to see if there is more than one bit
#define more_than_one(bb) (bb & (bb - 1))


inline U16 pop_count(U64 bb) {
	U16 ans = 0;
	while (bb) {
		ans++;
		bb &= bb - 1;
	}
	return ans;
}


inline char lsb(U64 bb) {
	char idx = 0;
	_BitScanForward64(&idx, bb);
	return idx;
}


inline void pop_lsb_discard(U64* bb) {
	*bb &= ((*bb) - 1);
}

inline char pop_lsb(U64* bb) {
	char a = lsb(*bb);
	pop_lsb_discard(bb);
	return a;
}



inline void DebugOutputBB(U64 bb) {
	printf("\n");
	for (int i = 0; i < 8; i++) {
		for (int n = 0; n < 8; n++) {
			printf("%jd", 1 & (bb >> (i * 8 + n)));
		}
		printf("\n");
	}
	printf("\n");
}

