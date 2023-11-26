#pragma once

// Empty is 0
// Pawn is 1
// Rook is 2
// Bishop is 3
// Knight is 4
// Queen is 5
// King is 6
// If black the leftmost bit is set

// e.g.
// 0001 white pawn
// 1001 black pawn
// 0010 white rook
// 0011 white bishop
// 0100 white knight
// 0101 white queen
// 0110 white king
// 1110 black king
// 1011 black bishop

// each piece can be fit into 4 bits. The board can be represented in 8 rows of 32 bytes
// the whole row is 8 unsigned integers
// we'll just use full chars for now tho
/*
#define PIECE_NONE 0

#define PIECE_PAWN 1
#define PIECE_ROOK 2
#define PIECE_BISHOP 3
#define PIECE_KNIGHT 4
#define PIECE_QUEEN 5
#define PIECE_KING 6
// Take a piece and or with one of these
//#define PIECE_WHITE 8
//#define PIECE_BLACK 16
#define CASTLE_LEGAL 0
#define CASTLE_ILLEGAL 32

// & with this to remove metadata
#define RAW_PIECE_DATA 7

// Three rightmost bits are the piece
// Next three bits are metadata: color
// and whether castling is legal
// Final two bits are for promotion
// 00 000 000

// .. this is kinda just like, move data actually...
#define PROMOTE_QUEEN 0
#define PROMOTE_ROOK 64
#define PROMOTE_BISHOP 128
#define PROMOTE_KNIGHT 192


int OPP_PIECE(val);*/
