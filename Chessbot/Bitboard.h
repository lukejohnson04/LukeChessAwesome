#pragma once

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


#define set_bit(bitboard, square) (bitboard |= (1ULL << (square)))
#define get_bit(bitboard, square) (bitboard & (1ULL << (square)))
#define pop_bit(bitboard, square) (bitboard ^= (1ULL << (square)))
#define square_bb(square) (1ULL << (square))
// handy trick to see if there is more than one bit
#define more_than_one(bb) (bb & (bb - 1))


static inline int pop_count(U64 bb) {
#if defined(_MSC_VER)
    return int(_mm_popcnt_u64(bb));
#else  // Assumed gcc or compatible compiler
    return __builtin_popcountll(bb);

#endif
}

static inline Square lsb(U64 bb) {
#if defined(__GNUC__)
	return int(__builtin_ctzll(bb));
#elif defined(_MSC_VER)
	#ifdef _WIN64
	long unsigned idx = 0;
	_BitScanForward64(&idx, bb);
	return Square(idx);
	#else
	unsigned long idx;
	if (bb&0xffffffff) {
		_BitScanForward(&idx, S32(bb));
		return Square(idx);
	} else {
		_BitScanForward(&idx, S32(b >> 32));
		return Square(idx + 32);
	}
	#endif
# else
	// Uh oh!
#endif
}

static inline void pop_lsb_discard(U64 &bb) {
	bb &= bb - 1;
}

static inline Square pop_lsb(U64 &bb) {
	const Square a = lsb(bb);
	bb &= bb - 1;
	return a;
}

static inline void DebugOutputBB(U64 bb) {
	printf("\n");
	for (int i = 0; i < 8; i++) {
		for (int n = 0; n < 8; n++) {
			printf("%lu", 1 & (bb >> (i * 8 + n)));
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

// not A file constant
const U64 not_a_file = 18374403900871474942ULL;

// not H file constant
const U64 not_h_file = 9187201950435737471ULL;

// not HG file constant
const U64 not_hg_file = 4557430888798830399ULL;

// not AB file constant
const U64 not_ab_file = 18229723555195321596ULL;

constexpr U64 castle_path_white_kingside = (1ULL << f1) | (1ULL << g1);
constexpr U64 castle_path_black_kingside = (1ULL << f8) | (1ULL << g8);
constexpr U64 castle_path_white_queenside = (1ULL << b1) | (1ULL << c1) | (1ULL << d1);
constexpr U64 castle_path_black_queenside = (1ULL << b8) | (1ULL << c8) | (1ULL << d8);


const U64 black_half = square_bb(32) - 1;
const U64 white_half = (~0ULL) ^ black_half;


constexpr U64 shift(U64 bb, Direction d) {
	return d == NORTH ? bb >> 8
			: d == SOUTH ? bb << 8
			: d == EAST ? (bb & not_h_file) << 1
			: d == WEST ? (bb & not_a_file) >> 1
			: d == NORTH_EAST ? (bb & not_h_file) >> 7
			: d == NORTH_WEST ? (bb & not_a_file) >> 9
			: d == SOUTH_EAST ? (bb & not_h_file) << 9
			: d == SOUTH_WEST ? (bb & not_a_file) << 7
			: 0;
}