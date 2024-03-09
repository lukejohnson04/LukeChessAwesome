#pragma once
#include "Bitboard.h"

// not A file constant
const U64 not_a_file = 18374403900871474942ULL;

// not H file constant
const U64 not_h_file = 9187201950435737471ULL;

// not HG file constant
const U64 not_hg_file = 4557430888798830399ULL;

// not AB file constant
const U64 not_ab_file = 18229723555195321596ULL;

const U64 black_half = square_bb(32) - 1;
const U64 white_half = (~0ULL) ^ black_half;
