#pragma once
#include "Bitboard.h"

void MagicInit();

uint32_t gen_random_u32_number();
U64 gen_random_u64_number();


extern U64 bishop_attacks[64 * 512];
extern U64 rook_attacks[64 * 4096];
extern U64 bishop_pseudo_attacks[64];
extern U64 rook_pseudo_attacks[64];

const U64 bishop_magic[];
const U64 rook_magic[];

extern const int bishop_occupancy_table[64];
extern const int rook_occupancy_table[64];

inline U64 get_bishop_attacks(U16 sqr, U64 occupancy) {
	// if we do this we get just the subset / raw data of occupiers
	occupancy &= bishop_pseudo_attacks[sqr];
	// remember to get the index its the occupancy
	occupancy *= bishop_magic[sqr];
	occupancy >>= (64 - bishop_occupancy_table[sqr]);
	return bishop_attacks[sqr * 512 + occupancy];
}


inline U64 get_rook_attacks(U16 sqr, U64 occupancy) {
	// if we do this we get just the subset / raw data of occupiers
	occupancy &= rook_pseudo_attacks[sqr];
	// remember to get the index its the occupancy
	occupancy *= rook_magic[sqr];
	occupancy >>= (64 - rook_occupancy_table[sqr]);
	return rook_attacks[sqr * 4096 + occupancy];
}