#pragma once
#include "Bitboard.h"

void MagicInit();

extern inline U64 get_rook_attacks(U16 sqr, U64 occupancy);
extern inline U64 get_bishop_attacks(U16 sqr, U64 occupancy);