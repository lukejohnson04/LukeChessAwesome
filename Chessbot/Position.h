#pragma once
#include <stdint.h>
#include "Bitboard.h"
#include "c_array.h"

#define SQUARES 64

#define PIECE_NONE 0

#define PIECE_COUNT 7
#define COLOR_CT 2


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
#define CASTLING		(1 << 14)
#define PROMOTION		(2 << 14)
#define EN_PASSANT		(3 << 14)


#define WHITE_CASTLE_KINGSIDE 1
#define WHITE_CASTLE_QUEENSIDE 2
#define BLACK_CASTLE_KINGSIDE 4
#define BLACK_CASTLE_QUEENSIDE 8

#define WHITE_CASTLED 1
#define BLACK_CASTLED 2


struct PositionState {
	char captured_piece;
	struct PositionState* prev;
};

typedef struct PositionState PositionState;

typedef struct {
	U64 white_all;
	U64 whitePawns;
	U64 whiteRooks;
	U64 whiteKnights;
	U64 whiteBishops;
	U64 whiteQueens;
	U64 whiteKing;


	U64 black_all;
	U64 blackPawns;
	U64 blackRooks;
	U64 blackKnights;
	U64 blackBishops;
	U64 blackQueens;
	U64 blackKing;

	int white_turn;
	int castling_rights;
	int en_passant_square;
	int is_check;
	int castled;

} Position;

void PositionSystemInit();
void PositionInit(Position* pos);
void PositionInitStartPos(Position* pos);
void GenerateSlidingMoves(Position* position, int piece_pos, int is_white, CArray* moves, char gen_straight_moves, char gen_diag_moves);
void GenerateKnightMoves(Position* position, int piece_pos, int is_white, CArray* moves);
void GeneratePawnMoves(Position* position, int piece_pos, int is_white, CArray* move);
void GenerateKingMoves(Position* position, U64 king_bb, int is_white, CArray* moves);

CArray *PositionGenerateMoves(Position* position, int for_white);
void PositionRemoveIllegalMoves(Position* position, CArray* moves);
void PositionMakeMove(Position* pos, U16 move);

char num_squares_to_edge[64][8];
char knight_control_map[64];
//extern char bishop_control_map[64];
//extern char queen_control_map[64];


U16 CreateMove(char from, char to);

U16 to_sqr(U16 move);
U16 from_sqr(U16 move);
U16 get_special_type(U16 move);
U16 get_promotion_type(U16 move);