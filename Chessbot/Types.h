#pragma once
#include <stdio.h>
#include <stdint.h>


#define U64 unsigned long long
#define U32 uint32_t
#define U16 uint16_t
#define U8  unsigned char

#define SQUARES 64

#define PIECE_NONE 0

#define PIECE_COUNT 7
#define COLOR_CT 2

#define NULL_MOVE 0


// first 12 bits are from and to in a move
// the last 4 bits are flags. promotion can be represented in 2 bits
// 0000
// 00 is queen
// 01 is bishop
// 10 is knight
// 11 is rook

#define PROMOTE_QUEEN	0
#define PROMOTE_BISHOP	(1 << 12)
#define PROMOTE_KNIGHT	(2 << 12)
#define PROMOTE_ROOK	(3 << 12)

// final two bits
// we don't really need the promotion bit but we might as well use it
#define CASTLING			(1 << 14)
#define PROMOTION			(2 << 14)
#define EN_PASSANT			(3 << 14)
#define SPECIAL_TYPE_NONE	(0)


#define WHITE_CASTLE_KINGSIDE 1
#define WHITE_CASTLE_QUEENSIDE 2
#define BLACK_CASTLE_KINGSIDE 4
#define BLACK_CASTLE_QUEENSIDE 8

#define WHITE_CASTLED 1
#define BLACK_CASTLED 2

// Enums used in indexing arrays
typedef enum {
	ANY,
	PAWN,
	KNIGHT,
	BISHOP,
	ROOK,
	QUEEN,
	KING
} PieceType;


typedef enum {
	WHITE,
	BLACK
} Color;


static inline U16 CreateMove(U16 from, U16 to) {
	return (to << 6) | from;
}

static inline U16 to_sqr(U16 move) {
	return (move >> 6) & 0x3F;
}

static inline U16 from_sqr(U16 move) {
	return move & 0x3F;
}

static inline U16 get_promotion_type(U16 move) {
	return move & 0x3000;
}

static inline U16 get_special_type(U16 move) {
	return move & 0xC000;
}

void output_move_str(U16 move);


typedef struct {
	U16 moves[218];
	int count;
} Moves;


void BestMoveOutput(U16 best_move);