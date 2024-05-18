#pragma once

struct Magic {
	U64 *ptr;
	U64	mask;
	U64 magic;
	int shift; // shift right (how many bits the square uses)
	U32 calc_index(U64 occupied) const {
		return U32(((occupied & mask) * magic) >> shift);
	}
};


U64 LineBB[64][64];
U64 BetweenBB[64][64];
U64 piece_attacks[7][64];
U64 PawnControlBB[2][64];

Magic magics_bishop[64];
Magic magics_rook[64];


// void MagicInit();

// uint32_t gen_random_u32_number();
// U64 gen_random_u64_number();

// //U64 get_bishop_attacks(U16 sqr, U64 occupancy);
// //U64 get_rook_attacks(U16 sqr, U64 occupancy);
// template<PieceType pt>
// static inline U64 attacks_bb(Square square, U64 occupied);
// static inline U64 attacks_bb(PieceType pt, Square square, U64 occupied);


// inline constexpr U64 get_rook_attacks(Square sqr, U64 occupancy);
// inline constexpr U64 get_bishop_attacks(Square sqr, U64 occupancy);