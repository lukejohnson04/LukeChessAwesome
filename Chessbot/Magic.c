#include "Magic.h"
#include "Bitboard.h"
#include "Position.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


typedef struct Magic {
	U64 *ptr;
	U64	mask;
	U64 magic;
	int shift; // shift right (how many bits the square uses)
} Magic;

inline U32 MagicCalcIndex(Magic *_num, U64 occupied) {
	return (U32)(((occupied & _num->mask) * _num->magic) >> _num->shift);
}

U64 piece_attacks[7][64];

Magic magics_bishop[64];
Magic magics_rook[64];

U64 bishop_occupancies[64];
U64 rook_occupancies[64];
U64 rook_attacks[64][4096];
U64 rook_attack_table[102400];
U64 bishop_attack_table[5248];


U64 bishop_occupancy(U16 pos) {
	U64 res = 0ULL;
	int og_rank = pos / 8;
	int og_file = pos % 8;
	for (int rank = og_rank + 1, file = og_file + 1; rank <= 6 && file <= 6; rank++, file++) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank + 1, file = og_file - 1; rank <= 6 && file >= 1; rank++, file--) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank - 1, file = og_file - 1; rank >= 1 && file >= 1; rank--, file--) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank - 1, file = og_file + 1; rank >= 1 && file <= 6; rank--, file++) res |= square_bb(rank * 8 + file);
	return res;
}

U64 rook_occupancy(U16 pos) {
	U64 res = 0ULL;
	int og_rank = pos / 8;
	int og_file = pos % 8;
	for (int rank = og_rank + 1; rank <= 6; rank++) res |= square_bb(rank * 8 + og_file);
	for (int rank = og_rank - 1; rank >= 1; rank--) res |= square_bb(rank * 8 + og_file);
	for (int file = og_file + 1; file <= 6; file++) res |= square_bb(og_rank * 8 + file);
	for (int file = og_file - 1; file >= 1; file--) res |= square_bb(og_rank * 8 + file);
	return res;
}



// generate bishop attacks
U64 gen_attacks_bishop(U16 pos, U64 occupancy) {
	U64 res = 0ULL;
	int og_rank = pos / 8;
	int og_file = pos % 8;
	for (int rank = og_rank + 1, file = og_file + 1; rank <= 7 && file <= 7; rank++, file++) {
		res |= square_bb(rank * 8 + file);
		if (square_bb(rank * 8 + file) & occupancy) {
			break;
		}
	}
	for (int rank = og_rank + 1, file = og_file - 1; rank <= 7 && file >= 0; rank++, file--) {
		res |= square_bb(rank * 8 + file);
		if (square_bb(rank * 8 + file) & occupancy) {
			break;
		}
	}
	for (int rank = og_rank - 1, file = og_file - 1; rank >= 0 && file >= 0; rank--, file--) {
		res |= square_bb(rank * 8 + file);
		if (square_bb(rank * 8 + file) & occupancy) {
			break;
		}
	}
	for (int rank = og_rank - 1, file = og_file + 1; rank >= 0 && file <= 7; rank--, file++) {
		res |= square_bb(rank * 8 + file);
		if (square_bb(rank * 8 + file) & occupancy) {
			break;
		}
	}
	return res;
}


U64 gen_attacks_rook(U16 pos, U64 occupancy) {
	U64 res = 0ULL;
	int og_rank = pos / 8;
	int og_file = pos % 8;
	for (int rank = og_rank + 1; rank <= 7; rank++) {
		res |= square_bb(rank * 8 + og_file);
		if (square_bb(rank * 8 + og_file) & occupancy) {
			break;
		}
	}
	for (int rank = og_rank - 1; rank >= 0; rank--) {
		res |= square_bb(rank * 8 + og_file);
		if (square_bb(rank * 8 + og_file) & occupancy) {
			break;
		}
	}
	for (int file = og_file + 1; file <= 7; file++) {
		res |= square_bb(og_rank * 8 + file);
		if (square_bb(og_rank * 8 + file) & occupancy) {
			break;
		}
	}
	for (int file = og_file - 1; file >= 0; file--) {
		res |= square_bb(og_rank * 8 + file);
		if (square_bb(og_rank * 8 + file) & occupancy) {
			break;
		}
	}
	return res;
}



U64 set_occupancy(int perm_num, int relevant_bits, U64 attack_mask) {
	U64 occupancy = 0ULL;
	// so we're looping over every possible subset of bits
	for (int i = 0; i < relevant_bits; i++) {
		U16 sqr = pop_lsb(&attack_mask);
		if (perm_num & square_bb(i)) {
			occupancy |= square_bb(sqr);
		}
	}
	return occupancy;
}

// 1804289383 - number used for all magic generations
// 1277857512 - zoborist hash number
static uint32_t state = 1804289383;

// generates a random 32-bit number
uint32_t gen_random_u32_number() {
	uint32_t num = state;
	num ^= num << 13;
	num ^= num >> 17;
	num ^= num << 5;
	state = num;
	return num;
}

U64 gen_random_u64_number() {
	// generate four 32 bit random numbers. Cut each number in half.
	// shift them all together to get final result;
	U64 num1, num2, num3, num4;
	num1 = (U64)gen_random_u32_number() & (0XFFFF);
	num2 = (U64)gen_random_u32_number() & (0XFFFF);
	num3 = (U64)gen_random_u32_number() & (0XFFFF);
	num4 = (U64)gen_random_u32_number() & (0XFFFF);
	return num1 | (num2 << 16) | (num3 << 32) | (num4 << 48);
}


U64 gen_magic_number() {
	return gen_random_u64_number() & gen_random_u64_number() & gen_random_u64_number();
}


// Helper function called at beginning of program. Finds magic numbers for both
// Bishop and Rook for every single square
Magic find_magic(U16 square, PieceType pt) {
	// Every possible subset
	U64 occupancies[4096];
	U64 attacks[4096];
	U64 used_attacks[4096];

	U64 attack_mask;
	if (pt == BISHOP) {
		attack_mask = bishop_occupancies[square];
	} else {
		attack_mask = rook_occupancies[square];
	}
	int relevant_bits = pop_count(pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
	Magic res;
	res.shift = 64 - relevant_bits;
	res.mask = (pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
	int indices = (1 << relevant_bits);

	// run through and initialize literally every possible subset
	for (int i = 0; i < indices; i++) {
		occupancies[i] = set_occupancy(i, relevant_bits, attack_mask);
		if (pt == BISHOP) {
			attacks[i] = gen_attacks_bishop(square, occupancies[i]);
		} else {
			attacks[i] = gen_attacks_rook(square, occupancies[i]);
		}
	}

	// generate magic number candidates until we find one that works
	for (int count = 0; count < 100000000; count++) {
		res.magic = gen_magic_number();
		// need at least 6 leftmost bits i suppose..?
		if (pop_count((attack_mask * res.magic) & 0xFF00000000000000) < 6) {
			continue;
		}
		
		memset(used_attacks, 0ULL, sizeof(U64) * 4096);
		int success = 1;
		// check if it works with every single subset
		for (int subset = 0; subset < indices; subset++) {
			// Note: bit shift the key (64-n). In this case, relevant bits is n
			U32 magic_index = MagicCalcIndex(&res,rook_occupancies[square]);
			// (U32)(((occupied & _num->mask) * _num->magic) >> _num->shift);
			magic_index = (U32)((occupancies[subset] * res.magic) >> (64 - relevant_bits));
			if (used_attacks[magic_index] != 0ULL) {
				success = 0;
				break;
			}

			used_attacks[magic_index] = attacks[subset];
		}
		if (success) {
			return res;
		}
	}
	printf("Something catastrophic has occurred\n");
	return res;
}




void GenMagicNumbers() {
	// init numbers
	U64 *last_magic = rook_attack_table;
	for (U16 sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, ROOK);
		magic.ptr = last_magic;
		last_magic += (1ULL << (64-magic.shift));
		magics_rook[sqr] = magic;
	}
	last_magic = bishop_attack_table;
	// printf("\n");
	for (U16 sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, BISHOP);
		if (magics_bishop[sqr].shift > magic.shift) {
			continue;
		}
		// printf("0x%llxULL\n", magic.magic);
		magic.ptr = last_magic;
		last_magic += (1ULL << (64-magic.shift));
		magics_bishop[sqr] = magic;
	}
}


static void InitPieceAttacks(int sqr) {
	const int rank = sqr / 8;
	const int file = sqr % 8;
	
	// pawns
	U64 white_control = 0ULL;
	U64 black_control = 0ULL;
	if (rank < 6) {
		if (file < 7) {
			set_bit(white_control, sqr + 9);
		} if (file > 0) {
			set_bit(white_control, sqr + 7);
		}
	} if (rank > 1) {
		if (file < 7) {
			set_bit(black_control, sqr - 7);
		} if (file > 0) {
			set_bit(black_control, sqr - 9);
		}
	}
	PawnControlBB[WHITE][sqr] = white_control;
	PawnControlBB[BLACK][sqr] = black_control;

	// knight
	U64 knight_moves = 0ULL;
	U64 knight_pos = 1ULL << sqr;
	if ((knight_pos >> 17) & not_h_file) knight_moves |= (knight_pos >> 17);
	if ((knight_pos >> 15) & not_a_file) knight_moves |= (knight_pos >> 15);
	if ((knight_pos >> 10) & not_hg_file) knight_moves |= (knight_pos >> 10);
	if ((knight_pos >> 6) & not_ab_file) knight_moves |= (knight_pos >> 6);
	if ((knight_pos << 17) & not_a_file) knight_moves |= (knight_pos << 17);
	if ((knight_pos << 15) & not_h_file) knight_moves |= (knight_pos << 15);
	if ((knight_pos << 10) & not_ab_file) knight_moves |= (knight_pos << 10);
	if ((knight_pos << 6) & not_hg_file) knight_moves |= (knight_pos << 6);

	piece_attacks[KNIGHT][sqr] = knight_moves;

	// Rook
	piece_attacks[ROOK][sqr] = rankBB(rank) ^ fileBB(file);

	// King
	piece_attacks[KING][sqr] = GenKingAttacksBB(square_bb(sqr));
}


void MagicInit() {
	for (U16 sqr = a8; sqr <= h1; sqr++) {
		bishop_occupancies[sqr] = bishop_occupancy(sqr);
		rook_occupancies[sqr] = rook_occupancy(sqr);
		// initialize piece attacks
		InitPieceAttacks(sqr);
	}

	GenMagicNumbers();
	// for (int i=0; i<100; i++) {
	// 	GenMagicNumbers();
	// }
	// init sliding pieces
	// rook first
	U64 *rook_ptr = rook_attack_table;
	U64 *bishop_ptr = bishop_attack_table;
	for (U16 sqr = a8; sqr <= h1; sqr++) {
		U64 mask_rook = rook_occupancies[sqr];
		U64 mask_bishop = bishop_occupancies[sqr];
		// fill up the actual attack structure
		int rook_relevant_bits = 64-magics_rook[sqr].shift;
		int bishop_relevant_bits = 64-magics_bishop[sqr].shift;

		int rook_indices = 1 << rook_relevant_bits;
		int bishop_indices = 1 << bishop_relevant_bits;		

		for (int ind = 0; ind < rook_indices; ind++) {
			// rook
			U64 occupancy = set_occupancy(ind, rook_relevant_bits, mask_rook);
			int magic_index = (int)((occupancy * magics_rook[sqr].magic) >> (64 - rook_relevant_bits));
			*(magics_rook[sqr].ptr+magic_index) = gen_attacks_rook(sqr, occupancy);
		} for (int ind = 0; ind < bishop_indices; ind++) {
			// bishop
			U64 occupancy = set_occupancy(ind, bishop_relevant_bits, mask_bishop);
			int magic_index = (int)((occupancy * magics_bishop[sqr].magic) >> (64 - bishop_relevant_bits));
			*(magics_bishop[sqr].ptr+magic_index) = gen_attacks_bishop(sqr, occupancy);
		}
	}

	int rook_table_size=0;
	U64 *r_att=rook_attack_table;
	for (int i=0; i<64; i++) {
		rook_table_size += (1 << (64-magics_rook[i].shift));
		r_att += (1ULL << (64-magics_rook[i].shift));
	}

	int bishop_table_size=0;
	U64 *b_att=rook_attack_table;
	for (int i=0; i<64; i++) {
		bishop_table_size += (1 << (64-magics_bishop[i].shift));
		b_att += (1ULL << (64-magics_bishop[i].shift));
	}
	// printf("Rook table size %d\nBishop table size %d\n",rook_table_size,bishop_attack_table)
}

inline U64 get_bishop_attacks(U16 sqr, U64 occupancy) {
	return magics_bishop[sqr].ptr[MagicCalcIndex(&magics_bishop[sqr],occupancy)];
}


inline U64 get_rook_attacks(U16 sqr, U64 occupancy) {
	return magics_rook[sqr].ptr[MagicCalcIndex(&magics_rook[sqr],occupancy)];
}

