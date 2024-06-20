#pragma once
#include <stdint.h>
#include <stdio.h>
#include "Types.h"
#if _WIN32 || _WIN64
#include <intrin.h>
#endif


#define FileABB ((U64)0x0101010101010101ULL)
#define FileBBB (FileABB << 1)
#define FileCBB (FileABB << 2)
#define FileDBB (FileABB << 3)
#define FileEBB (FileABB << 4)
#define FileFBB (FileABB << 5)
#define FileGBB (FileABB << 6)
#define FileHBB (FileABB << 7)

#define Rank8BB ((U64)0xFF)
#define Rank7BB (Rank8BB << (1*8))
#define Rank6BB (Rank8BB << (2*8))
#define Rank5BB (Rank8BB << (3*8))
#define Rank4BB (Rank8BB << (4*8))
#define Rank3BB (Rank8BB << (5*8))
#define Rank2BB (Rank8BB << (6*8))
#define Rank1BB (Rank8BB << (7*8))

#define rankBB(num) (Rank8BB << ((num)*8))
#define fileBB(num) (FileABB << ((num)))


#define rank_of_sqr(sqr) (rankBB(sqr/8))
#define file_of_sqr(sqr) (fileBB(sqr%8))


// not A file constant
extern const U64 not_a_file;

// not H file constant
extern const U64 not_h_file;

// not HG file constant
extern const U64 not_hg_file;

// not AB file constant
extern const U64 not_ab_file;

extern const U64 black_half;
extern const U64 white_half;

// extern const U64 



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


static inline U16 pop_count(U64 bb) {
	return (U16)_mm_popcnt_u64(bb);
}

static inline int pop_count_32(U64 bb) {
	return (int)_mm_popcnt_u64(bb);
}

static inline U64 pop_count_u64(U64 bb) {
	return _mm_popcnt_u64(bb);
}


// pext instructions
#include <immintrin.h>
#define pext(a,b) _pext_u64(a,b)


static inline U16 lsb(U64 bb) {
#if defined(__GNUC__)
	return __builtin_ctzll(bb);
#elif defined(_MSC_VER)
	long unsigned idx = 0;
	_BitScanForward64(&idx, bb);
	return (U16)idx;
#endif
}

static inline U32 lsb_u32(U64 bb) {
#if defined(__GNUC__)
	return __builtin_ctzll(bb);
#elif defined(_MSC_VER)
	unsigned long idx = 0;
	_BitScanForward64(&idx, bb);
	return idx;
#endif
}


static inline void pop_lsb_discard(U64* bb) {
	*bb &= (*bb - 1);
}

static inline U16 pop_lsb(U64* bb) {
	U16 a = lsb(*bb);
	*bb &= *bb - 1;
	return a;
}

static inline U32 pop_lsb_u32(U64* bb) {
	U32 a = lsb_u32(*bb);
	*bb &= *bb - 1;
	return a;
}


static inline void DebugOutputBB(U64 bb) {
	printf("\n");
	for (int i = 0; i < 8; i++) {
		for (int n = 0; n < 8; n++) {
			printf("%lld", 1 & (bb >> (i * 8 + n)));
		}
		printf("\n");
	}
	printf("\n");
}


// fills and spawns
static inline U64 fill_south(U64 bb) {
	bb |= (bb << 8);
	bb |= (bb << 16);
	bb |= (bb << 32);
	return bb;
}

static inline U64 fill_north(U64 bb) {
	bb |= (bb >> 8);
	bb |= (bb >> 16);
	bb |= (bb >> 32);
	return bb;
}

static inline U64 span_front_north(U64 bb) {
	return (fill_north(bb) >> 8);
}

static inline U64 span_front_south(U64 bb) {
	return (fill_south(bb) << 8);
}

static inline U64 flipVertical(U64 x) {
    return  ( (x << 56)                           ) |
            ( (x << 40) & 0x00ff000000000000) |
            ( (x << 24) & 0x0000ff0000000000) |
            ( (x <<  8) & 0x000000ff00000000) |
            ( (x >>  8) & 0x00000000ff000000) |
            ( (x >> 24) & 0x0000000000ff0000) |
            ( (x >> 40) & 0x000000000000ff00) |
            ( (x >> 56) );
}