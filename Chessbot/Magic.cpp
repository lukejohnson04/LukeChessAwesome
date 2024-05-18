#include "Magic.h"
#include "Bitboard.h"
#include "Position.h"


// struct Magic {
// 	U64 *ptr;
// 	U64	mask;
// 	U64 magic;
// 	int shift; // shift right (how many bits the square uses)
// 	U32 calc_index(U64 occupied) const {
// 		return U32(((occupied & mask) * magic) >> shift);
// 	}
// };

U64 bishop_occupancies[64];
U64 rook_occupancies[64];

// using plain magic bitboards, there are 512 possible
// bishop subsets and 4096 possible rook subsets
// all possible attacks for all squares

// make this smaller
// TODO: make this smaller
U64 rook_attack_table[102400];
U64 bishop_attack_table[5248];

// using fancy magics, each square has its own unique table and size.

// perfect magic number table for each square

#if defined(DEBUG) || defined(PROFILE)
constexpr U64 prebaked_rook_magics[64] = {
	0x8a80104000800020ULL,
	0x140002000100040ULL,
	0x2801880a0017001ULL,
	0x100081001000420ULL,
	0x200020010080420ULL,
	0x3001c0002010008ULL,
	0x8480008002000100ULL,
	0x2080088004402900ULL,
	0x800098204000ULL,
	0x2024401000200040ULL,
	0x100802000801000ULL,
	0x120800800801000ULL,
	0x208808088000400ULL,
	0x2802200800400ULL,
	0x2200800100020080ULL,
	0x801000060821100ULL,
	0x80044006422000ULL,
	0x100808020004000ULL,
	0x12108a0010204200ULL,
	0x140848010000802ULL,
	0x481828014002800ULL,
	0x8094004002004100ULL,
	0x4010040010010802ULL,
	0x20008806104ULL,
	0x100400080208000ULL,
	0x2040002120081000ULL,
	0x21200680100081ULL,
	0x20100080080080ULL,
	0x2000a00200410ULL,
	0x20080800400ULL,
	0x80088400100102ULL,
	0x80004600042881ULL,
	0x4040008040800020ULL,
	0x440003000200801ULL,
	0x4200011004500ULL,
	0x188020010100100ULL,
	0x14800401802800ULL,
	0x2080040080800200ULL,
	0x124080204001001ULL,
	0x200046502000484ULL,
	0x480400080088020ULL,
	0x1000422010034000ULL,
	0x30200100110040ULL,
	0x100021010009ULL,
	0x2002080100110004ULL,
	0x202008004008002ULL,
	0x20020004010100ULL,
	0x2048440040820001ULL,
	0x101002200408200ULL,
	0x40802000401080ULL,
	0x4008142004410100ULL,
	0x2060820c0120200ULL,
	0x1001004080100ULL,
	0x20c020080040080ULL,
	0x2935610830022400ULL,
	0x44440041009200ULL,
	0x280001040802101ULL,
	0x2100190040002085ULL,
	0x80c0084100102001ULL,
	0x4024081001000421ULL,
	0x20030a0244872ULL,
	0x12001008414402ULL,
	0x2006104900a0804ULL,
	0x1004081002402ULL
};

constexpr U64 prebaked_bishop_magics[64] = {
	0x40040844404084ULL,
	0x2004208a004208ULL,
	0x10190041080202ULL,
	0x108060845042010ULL,
	0x581104180800210ULL,
	0x2112080446200010ULL,
	0x1080820820060210ULL,
	0x3c0808410220200ULL,
	0x4050404440404ULL,
	0x21001420088ULL,
	0x24d0080801082102ULL,
	0x1020a0a020400ULL,
	0x40308200402ULL,
	0x4011002100800ULL,
	0x401484104104005ULL,
	0x801010402020200ULL,
	0x400210c3880100ULL,
	0x404022024108200ULL,
	0x810018200204102ULL,
	0x4002801a02003ULL,
	0x85040820080400ULL,
	0x810102c808880400ULL,
	0xe900410884800ULL,
	0x8002020480840102ULL,
	0x220200865090201ULL,
	0x2010100a02021202ULL,
	0x152048408022401ULL,
	0x20080002081110ULL,
	0x4001001021004000ULL,
	0x800040400a011002ULL,
	0xe4004081011002ULL,
	0x1c004001012080ULL,
	0x8004200962a00220ULL,
	0x8422100208500202ULL,
	0x2000402200300c08ULL,
	0x8646020080080080ULL,
	0x80020a0200100808ULL,
	0x2010004880111000ULL,
	0x623000a080011400ULL,
	0x42008c0340209202ULL,
	0x209188240001000ULL,
	0x400408a884001800ULL,
	0x110400a6080400ULL,
	0x1840060a44020800ULL,
	0x90080104000041ULL,
	0x201011000808101ULL,
	0x1a2208080504f080ULL,
	0x8012020600211212ULL,
	0x500861011240000ULL,
	0x180806108200800ULL,
	0x4000020e01040044ULL,
	0x300000261044000aULL,
	0x802241102020002ULL,
	0x20906061210001ULL,
	0x5a84841004010310ULL,
	0x4010801011c04ULL,
	0xa010109502200ULL,
	0x4a02012000ULL,
	0x500201010098b028ULL,
	0x8040002811040900ULL,
	0x28000010020204ULL,
	0x6000020202d0240ULL,
	0x8918844842082200ULL,
	0x4010011029020020ULL
};
#endif




constexpr int bishop_occupancy_table[64] = {
	6, 5, 5, 5, 5, 5, 5, 6,
	5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 7, 7, 7, 7, 5, 5,
	5, 5, 7, 9, 9, 7, 5, 5,
	5, 5, 7, 9, 9, 7, 5, 5,
	5, 5, 7, 7, 7, 7, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5,
	6, 5, 5, 5, 5, 5, 5, 6
};


constexpr int rook_occupancy_table[64] = {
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
	return gen_random_u64_number() & gen_random_u64_number() & gen_random_u64_number();
}


// Helper function called at beginning of program. Finds magic numbers for both
// Bishop and Rook for every single square
Magic find_magic(Square square, PieceType pt) {
#if defined(DEBUG) || defined(PROFILE)
	printf("123");
	Magic res;
	if (pt == BISHOP) {
		res.magic = prebaked_bishop_magics[square];
	} else {
		res.magic = prebaked_rook_magics[square];
	}
	int relevant_bits = pop_count(pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
	res.mask = (pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
	res.shift = 64-relevant_bits;

	return res;
#else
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
		attack_mask = bishop_occupancies[square];
	} else {
		attack_mask = rook_occupancies[square];
	}
	int relevant_bits = pop_count(pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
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
			res.mask = (pt == ROOK ? rook_occupancies[square] : bishop_occupancies[square]);
			res.shift = 64-relevant_bits;
			return res;
		}
	}
	printf("Something catastrophic has occurred\n");
	return res;
#endif
}




void GenMagicNumbers() {
	// init numbers
	U64 *last_magic = rook_attack_table;
	for (Square sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, ROOK);
		printf("0x%lxULL\n", magic.magic);
		magic.ptr = last_magic;
		last_magic += (1ULL << (64-magic.shift));
		magics_rook[sqr] = magic;
	}

	last_magic = bishop_attack_table;
	printf("\n");
	for (Square sqr = a8; sqr <= h1; sqr++) {
		Magic magic = find_magic(sqr, BISHOP);
		printf("0x%lxULL\n", magic.magic);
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
	for (Square sqr = a8; sqr <= h1; sqr++) {
		bishop_occupancies[sqr] = bishop_occupancy(sqr);
		rook_occupancies[sqr] = rook_occupancy(sqr);
		// initialize piece attacks
		InitPieceAttacks(sqr);
	}
	GenMagicNumbers();
	// init sliding pieces
	// rook first
	U64 *rook_ptr = rook_attack_table;
	U64 *bishop_ptr = bishop_attack_table;
	for (Square sqr = a8; sqr <= h1; sqr++) {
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

	printf("Rook table entries:%d\n", rook_table_size);
	printf("Bishop table entires:%d\n", bishop_table_size);
}

// inline constexpr U64 get_bishop_attacks(Square sqr, U64 occupancy) {
// 	// if we do this we get just the subset / raw data of occupiers
// 	U64 *aptr = magics_bishop[sqr].ptr;
// 	occupancy &= magics_bishop[sqr].mask;
// 	// remember to get the index its the occupancy
// 	occupancy *= magics_bishop[sqr].magic;
// 	occupancy >>= magics_bishop[sqr].shift;
// 	return aptr[occupancy];
// }


// inline constexpr U64 get_rook_attacks(Square sqr, U64 occupancy) {
// 	// if we do this we get just the subset / raw data of occupiers
// 	U64 *aptr = magics_rook[sqr].ptr;
// 	occupancy &= magics_rook[sqr].mask;
// 	// remember to get the index its the occupancy
// 	occupancy *= magics_rook[sqr].magic;
// 	occupancy >>= magics_rook[sqr].shift;
// 	return aptr[occupancy];
// }

template<PieceType pt>
static inline U64 attacks_bb(Square square, U64 occupied) {
	switch(pt) {
	case ROOK:
		return magics_rook[square].ptr[magics_rook[square].calc_index(occupied)];
	case BISHOP:
		return magics_bishop[square].ptr[magics_bishop[square].calc_index(occupied)];
	case QUEEN:
		return attacks_bb<ROOK>(square, occupied) | attacks_bb<BISHOP>(square, occupied);
	default:
		return piece_attacks[pt][square];
	}
}

static inline U64 attacks_bb(PieceType pt, Square square, U64 occupied) {
	switch(pt) {
	case ROOK:
		return magics_rook[square].ptr[magics_rook[square].calc_index(occupied)];
	case BISHOP:
		return magics_bishop[square].ptr[magics_bishop[square].calc_index(occupied)];
	case QUEEN:
		return attacks_bb<BISHOP>(square, occupied) | attacks_bb<ROOK>(square, occupied);
	default:
		return piece_attacks[pt][square];
	}
}