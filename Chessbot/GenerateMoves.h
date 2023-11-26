#pragma once
#include "Position.h"

// bits 0-5 start square
// bits 6-11 target square
// bits 12-13 promotion piece type
// bits 14-15 flags
//		-- Castle     = 1
//		-- Promotion  = 2
//		-- En passant = 3

// rework later maybe ? lol gonna have it as check for now tho
#define MOVE_CHECK 1 << 12
#define CASTLING   2 << 12
#define EN_PASSANT 3 << 14


inline uint16_t CreateMove(char from, char to) {
	uint16_t res = to;
	res <<= 6;
	res |= from;
	return res;
}

inline uint8_t to_sqr(uint16_t move) {
	return (move >> 6) & 0x3F;
}
inline uint8_t from_sqr(uint16_t move) {
	return move & 0x3F;
}

inline int is_check(uint16_t move) {
	return (move & MOVE_CHECK);
}

uint16_t CreateMove(char from, char to);

void GenerateAttackBitboard(Position *pos, Bitboard bb_colors[COLOR_CT], CArray *candidates, char turn);