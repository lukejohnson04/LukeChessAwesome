#pragma once

U64 piece_attacks[7][64];

void MagicInit();

uint32_t gen_random_u32_number();
U64 gen_random_u64_number();

//U64 get_bishop_attacks(U16 sqr, U64 occupancy);
//U64 get_rook_attacks(U16 sqr, U64 occupancy);
template<PieceType pt>
inline U64 attacks_bb(Square square, U64 occupied);
inline U64 attacks_bb(PieceType pt, Square square, U64 occupied);


inline constexpr U64 get_rook_attacks(Square sqr, U64 occupancy);
inline constexpr U64 get_bishop_attacks(Square sqr, U64 occupancy);