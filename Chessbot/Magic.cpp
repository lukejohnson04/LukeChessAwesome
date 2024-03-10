#include "Magic.h"
#include "Bitboard.h"
#include "Position.h"



U64 bishop_pseudo_attacks[64];
U64 rook_pseudo_attacks[64];

// using plain magic bitboards, there are 512 possible
// bishop subsets and 4096 possible rook subsets
// all possible attacks for all squares

U64 rook_attack_table[102400];
U64 bishop_attack_table[5248];

// using fancy magics, each square has its own unique table and size.
struct Magic {
	U64 *ptr;
	U64	mask;
	U64 magic;
	int shift; // shift right (how many bits the square uses)
};

// perfect magic number table for each square
Magic magics_bishop[64];
Magic magics_rook[64];

const int bishop_occupancy_table[64] = {
	6, 5, 5, 5, 5, 5, 5, 6,
	5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 7, 7, 7, 7, 5, 5,
	5, 5, 7, 9, 9, 7, 5, 5,
	5, 5, 7, 9, 9, 7, 5, 5,
	5, 5, 7, 7, 7, 7, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5,
	6, 5, 5, 5, 5, 5, 5, 6
};


const int rook_occupancy_table[64] = {
	12, 11, 11, 11, 11, 11, 11, 12,
	11, 10, 10, 10, 10, 10, 10, 11,
	11, 10, 10, 10, 10, 10, 10, 11,
	11, 10, 10, 10, 10, 10, 10, 11,
	11, 10, 10, 10, 10, 10, 10, 11,
	11, 10, 10, 10, 10, 10, 10, 11,
	11, 10, 10, 10, 10, 10, 10, 11,
	12, 11, 11, 11, 11, 11, 11, 12
};


U64 bishop_occupancy(Square pos) {
	U64 res = 0ULL;
	int og_rank = pos / 8;
	int og_file = pos % 8;
	for (int rank = og_rank + 1, file = og_file + 1; rank <= 6 && file <= 6; rank++, file++) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank + 1, file = og_file - 1; rank <= 6 && file >= 1; rank++, file--) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank - 1, file = og_file - 1; rank >= 1 && file >= 1; rank--, file--) res |= square_bb(rank * 8 + file);
	for (int rank = og_rank - 1, file = og_file + 1; rank >= 1 && file <= 6; rank--, file++) res |= square_bb(rank * 8 + file);
	return res;
}

U64 rook_occupancy(Square pos) {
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
U64 gen_attacks_bishop(Square pos, U64 occupancy) {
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


U64 gen_attacks_rook(Square pos, U64 occupancy) {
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
		Square sqr = pop_lsb(attack_mask);
		if (perm_num & square_bb(i)) {
			occupancy |= square_bb(sqr);
		}
	}
	return occupancy;
}

// 1804289383 - number used for all magic generations
// 1277857512 - zoborist hash number
static uint32_t pseudo_rand_seed_state = 1804289383;

// generates a random 32-bit number
uint32_t gen_random_u32_number() {
	uint32_t num = pseudo_rand_seed_state;
	num ^= num << 13;
	num ^= num >> 17;
	num ^= num << 5;
	pseudo_rand_seed_state = num;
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
	return Xoshiro256GetRand() & Xoshiro256GetRand() & Xoshiro256GetRand();
}


// Helper function called at beginning of program. Finds magic numbers for both
// Bishop and Rook for every single square
Magic find_magic(Square square, PieceType pt) {
	Magic res;
	// Every possible subset
	// PS: NONE OF THIS MEMORY EVER GETS FREED LMAO
	U64 occupancies[4096];
	U64 attacks[4096];
	U64 used_attacks[4096];

	// if (occupancies == NULL || attacks == NULL || used_attacks == NULL) {
	// 	printf("Couldn't allocate enough space to generate magic numbers!!");
	// 	return 0ULL;
	// }
	
	U64 attack_mask;
	if (pt == BISHOP) {
		attack_mask = bishop_pseudo_attacks[square];
	} else {
		attack_mask = rook_pseudo_attacks[square];
	}
	int relevant_bits = pop_count(pt == ROOK ? rook_pseudo_attacks[square] : bishop_pseudo_attacks[square]);
	// there are 2^n possible subsets to run on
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
		U64 magic_num = gen_magic_number();
		// need at least 6 leftmost bits i suppose..?
		if (pop_count((attack_mask * magic_num) & 0xFF00000000000000) < 6) {
			continue;
		}
		// 2. multiply key by magic number to obtain index hashing. here we generate them using trial and error
		
		memset(used_attacks, 0ULL, sizeof(U64) * 4096);
		int success = 1;
		// check if it works with every single subset
		for (int subset = 0; subset < indices; subset++) {
			// Note: bit shift the key (64-n). In this case, relevant bits is n
			U32 magic_index = (U32)((occupancies[subset] * magic_num) >> (64 - relevant_bits));
			// here is where we check if it actually works or not
			// we check if the generated index already has a value. if it does,
			// that means there was a collision, and it isn't a perfect hash.
			if (used_attacks[magic_index] != 0ULL) {
				success = 0;
				break;
			} else {
				used_attacks[magic_index] = attacks[subset];
			}
		}
		if (success) {
			res.magic = magic_num;
			res.mask = (pt == ROOK ? rook_pseudo_attacks[square] : bishop_pseudo_attacks[square]);
			res.shift = 64-relevant_bits;
			return res;
		}
	}
	printf("Something catastrophic has occurred\n");
	return res;
}




void GenMagicNumbers() {
	// init numbers
	U64 *last_magic = rook_attack_table;
	for (Square sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, ROOK);
		printf("0x%llxULL\n", magic.magic);
		magic.ptr = last_magic;
		last_magic += (1ULL << (64-magic.shift));
		magics_rook[sqr] = magic;
	}

	last_magic = bishop_attack_table;
	printf("\n");
	for (Square sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, BISHOP);
		printf("0x%llxULL\n", magic.magic);
		magic.ptr = last_magic;
		last_magic += (1ULL << (64-magic.shift));
		magics_bishop[sqr] = magic;
	}
}


constexpr static void InitPieceAttacks(int sqr) {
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
	for (Square sqr = a8; sqr <= h1; sqr++) {
		bishop_pseudo_attacks[sqr] = bishop_occupancy(sqr);
		rook_pseudo_attacks[sqr] = rook_occupancy(sqr);
		// initialize piece attacks
		InitPieceAttacks(sqr);
	}
	GenMagicNumbers();
	// init sliding pieces
	// rook first
	U64 *rook_ptr = rook_attack_table;
	U64 *bishop_ptr = bishop_attack_table;
	for (Square sqr = a8; sqr <= h1; sqr++) {
		U64 mask_rook = rook_pseudo_attacks[sqr];
		U64 mask_bishop = bishop_pseudo_attacks[sqr];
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

	printf("Rook table entries:%d\n", rook_table_size);
	printf("Bishop table entires:%d\n", bishop_table_size);
}

inline constexpr U64 get_bishop_attacks(Square sqr, U64 occupancy) {
	// if we do this we get just the subset / raw data of occupiers
	U64 *aptr = magics_bishop[sqr].ptr;
	occupancy &= magics_bishop[sqr].mask;
	// remember to get the index its the occupancy
	occupancy *= magics_bishop[sqr].magic;
	occupancy >>= magics_bishop[sqr].shift;
	return aptr[occupancy];
}


inline constexpr U64 get_rook_attacks(Square sqr, U64 occupancy) {
	// if we do this we get just the subset / raw data of occupiers
	U64 *aptr = magics_rook[sqr].ptr;
	occupancy &= magics_rook[sqr].mask;
	// remember to get the index its the occupancy
	occupancy *= magics_rook[sqr].magic;
	occupancy >>= magics_rook[sqr].shift;
	return aptr[occupancy];
}

template<PieceType pt>
inline U64 attacks_bb(Square square, U64 occupied) {
	switch(pt) {
	case ROOK:
		return get_rook_attacks(square, occupied);
	case BISHOP:
		return get_bishop_attacks(square, occupied);
	case QUEEN:
		return attacks_bb<ROOK>(square, occupied) | attacks_bb<BISHOP>(square, occupied);
	default:
		return piece_attacks[pt][square];
	}
}

inline U64 attacks_bb(PieceType pt, Square square, U64 occupied) {
	switch(pt) {
	case ROOK:
		return get_rook_attacks(square, occupied);
	case BISHOP:
		return get_bishop_attacks(square, occupied);
	case QUEEN:
		return get_rook_attacks(square, occupied) | get_bishop_attacks(square, occupied);
	default:
		return piece_attacks[pt][square];
	}
}