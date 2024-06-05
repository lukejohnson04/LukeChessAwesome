#pragma once
#include "Bitboard.h"

void MagicInit();

uint32_t gen_random_u32_number();
U64 gen_random_u64_number();


extern U64 piece_attacks[7][64];

U64 get_bishop_attacks(U16 sqr, U64 occupancy);
U64 get_rook_attacks(U16 sqr, U64 occupancy);
U64 attacks_bb(PieceType pt, U16 square, U64 occupied);
