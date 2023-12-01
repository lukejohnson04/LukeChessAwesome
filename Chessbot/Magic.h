#pragma once
#include "Bitboard.h"

void MagicInit();

uint32_t gen_random_u32_number();
U64 gen_random_u64_number();
extern inline U64 get_rook_attacks(U16 sqr, U64 occupancy);
extern inline U64 get_bishop_attacks(U16 sqr, U64 occupancy);