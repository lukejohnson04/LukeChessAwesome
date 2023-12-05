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


inline U16 CreateMove(U16 from, U16 to) {
	return (to << 6) | from;
}

inline U16 to_sqr(U16 move) {
	return (move >> 6) & 0x3F;
}

inline U16 from_sqr(U16 move) {
	return move & 0x3F;
}

inline U16 get_promotion_type(U16 move) {
	return move & 0x3000;
}

inline U16 get_special_type(U16 move) {
	return move & 0xC000;
}


typedef struct {
	U16 moves[218];
	int count;
} Moves;



inline void AddMove(Moves* moves, U16 move) {
	moves->moves[moves->count++] = move;
}

inline void RemoveMove(Moves* moves, int index) {
	moves->moves[index] = moves->moves[--moves->count];
}

inline void SwapMove(Moves* moves, int index1, int index2) {
	U16 temp = moves->moves[index1];
	moves->moves[index1] = moves->moves[index2];
	moves->moves[index2] = temp;
}

void DebugMoves(Moves moves);




// Board state linked list
typedef struct {
	int captured;
	U16 last_move;
	PieceType captured_piece;
	int castling_rights;
	int is_check;

	U64 blockers_for_king[2];
	
	U16 king_squares[2];
	U16 en_passant_square;

	U64 attacks[2];
	int castled;
} PositionState;



typedef struct {

	U64 pieceBB[7];
	U64 colorBB[2];
	
	U64 blockers_for_king[2];
	U16 king_squares[2];
	Color turn;
	
	char board[64];
	U64 hash;

	int is_check;
	int castling_rights;
	int castled;
	U16 en_passant_square;

	U16 last_move;

	U16 halfmove_clock;
	U16 fullmove_counter;

	PositionState states[256];
	PositionState* st;
} Position;



U64 Pieces(Position *position, PieceType pt, Color color);

// Generates an attack ray based on occupied squares
U64 attacks_bb(PieceType pt, U16 square, U64 occupied);
U64 attackers_to(Position* position, U16 target, U64 occupied);

int does_piece_attack_square(Position* position, PieceType pt, U16 piece_pos, U16 target);
int does_piece_attack_bb(Position* position, PieceType pt, U16 piece_pos, U64 target);

void PositionSystemInit();
void PositionInit(Position* pos);
void PositionInitStartPos(Position* pos);
void PositionLoadFen(Position* pos, const char* fen);


void GenerateKnightMoves(Position* position, U16 piece_pos, Color turn, Moves* moves);
void GeneratePawnMoves(Position* position, U16 piece_pos, Color turn, Moves* moves);

Moves PositionGenerateMoves(Position* position, Color turn);
void PositionRemoveIllegalMoves(Position* position, Moves* moves);
int PositionIsCheck(Position* position, Color turn);
void PositionMakeMove(Position* pos, U16 move);
void PositionUnmakeMove(Position* pos);


void DebugOutputPosition(Position *pos);

int IsMoveLegal(Position* position, U16 move);


inline PieceType PositionGetPiece(Position* position, U16 square) {
	return position->board[square] & 7;
}

inline PieceType PositionGetColor(Position* position, U16 square) {
	return position->board[square] >> 4;
}


inline U64 GenKingAttacksBB(U64 king_bb) {
	if ((king_bb & FileHBB) == 0) {
		king_bb |= (king_bb << 1);
	} if ((king_bb & FileABB) == 0) {
		king_bb |= (king_bb >> 1);
	}
	king_bb |= (king_bb << 8);
	king_bb |= (king_bb >> 8);
	return king_bb;
}




U64 CalculateBlockers(Position* pos, Color color);

int aligned(U16 sq1, U16 sq2);

extern char num_squares_to_edge[64][8];
extern char knight_control_map[64];
extern U64 BetweenBB[64][64];
extern U64 piece_attacks[7][64];

extern const char startpos_fen[];
//extern char bishop_control_map[64];
//extern char queen_control_map[64];

extern U64 precomputed_knight_moves[64];



U64 IncrementHash(Position* pos, U64 hash, U16 move);