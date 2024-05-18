#pragma once

#define internal_function static
#define global_variable static
#define local_persist static


typedef uint64_t U64;
typedef uint32_t U32;
typedef uint16_t U16;
typedef uint8_t U8;

typedef int64_t S64;
typedef int32_t S32;
typedef int16_t S16;
typedef int8_t S8;

#define MAX(a,b) (((a)>(b))?(a):(b))
#define MIN(a,b) (((a)<(b))?(a):(b))


// Types
typedef U8 NodeType;


#define SQUARES 64

#define PIECE_NONE 0

#define PIECE_COUNT 7
#define COLOR_CT 2

#define MOVE_NULL 65
#define MOVE_NONE 0
#define DEPTH_NONE 0
#define MAX_DEPTH 250

#define EVAL_NONE 10000000
#define INF 9999999
#define INF_FLOOR (9999999 - MAX_DEPTH)

#define OPENING 0
#define MIDDLEGAME 1
#define ENDGAME 2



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

typedef U8 PieceType;
typedef U8 MoveType;
typedef U8 Color;
typedef U16 Move;

typedef int Square;

// Enums used in indexing arrays
enum {
	ANY,
	PAWN,
	KNIGHT,
	BISHOP,
	ROOK,
	QUEEN,
	KING
};

enum : U8 {
	WHITE,
	BLACK,
	COLOR_LAST=2
};

enum {
	a8, b8, c8, d8, e8, f8, g8, h8,
	a7, b7, c7, d7, e7, f7, g7, h7,
	a6, b6, c6, d6, e6, f6, g6, h6,
	a5, b5, c5, d5, e5, f5, g5, h5,
	a4, b4, c4, d4, e4, f4, g4, h4,
	a3, b3, c3, d3, e3, f3, g3, h3,
	a2, b2, c2, d2, e2, f2, g2, h2,
	a1, b1, c1, d1, e1, f1, g1, h1,
	SQUARE_NONE = 65,
	SQUARE_COUNT = 64
};

enum Direction : int {
	NORTH = 8,
	EAST = -1,
	SOUTH = -NORTH,
	WEST = -EAST,

	NORTH_EAST = NORTH + EAST,
	NORTH_WEST = NORTH + WEST,
	SOUTH_EAST = SOUTH + EAST,
	SOUTH_WEST = SOUTH + WEST,
	
	DIR_COUNT=8
};

// Flip color - ugly, i know
// constexpr Color operator~(Color c) { return Color(c ^ BLACK); }

constexpr static inline U16 CreateMove(Square from, Square to) {
	return U16((to << 6) + from);
}

constexpr static inline Square to_sqr(U16 move) {
	return Square((move >> 6) & 0x3F);
}

constexpr static inline Square from_sqr(U16 move) {
	return Square(move & 0x3F);
}

constexpr static inline U16 get_promotion_type(U16 move) {
	return move & 0x3000;
}

constexpr static inline U16 get_special_type(U16 move) {
	return move & 0xC000;
}

void output_move_str(U16 move);


#define MAX_MOVES 256

struct MoveList {
	Move moves[MAX_MOVES], *last;
	int count;
};

struct Moves {
	U16 moves[216];
	int count;
};

enum {
	MOVE_TYPE_CAPTURE,
	MOVE_TYPE_EVASION,
	MOVE_TYPE_CHECK,
	MOVE_TYPE_NORMAL,
	MOVE_TYPE_NONE
};

void BestMoveOutput(U16 best_move);

// ply is depth from root
static inline int eval_mated_in(int ply) {
	return -INF + 1 + ply;
}

void output_move_str(U16 move) {
	Square from = from_sqr(move);
	Square to = to_sqr(move);
	int from_col = from % 8;
	int from_row = -(from / 8) + 8;
	int to_col = to % 8;
	int to_row = -(to / 8) + 8;
	//printf("Eval after best move: %d\n", best_eval);
	U16 special_type = get_special_type(move);
	if (special_type == 0 || special_type == CASTLING || special_type == EN_PASSANT) {
		printf("%c%d%c%d", from_col + 'a', from_row, to_col + 'a', to_row);
	} else if (special_type == PROMOTION) {
		U16 promotion_type = get_promotion_type(move);
		char promotion_char = 'w';
		if (promotion_type == PROMOTE_QUEEN) {
			promotion_char = 'q';
		} else if (promotion_type == PROMOTE_ROOK) {
			promotion_char = 'r';
		} else if (promotion_type == PROMOTE_KNIGHT) {
			promotion_char = 'n';
		}
		else if (promotion_type == PROMOTE_BISHOP) {
			promotion_char = 'b';
		}
		printf("%c%d%c%d%c", from_col + 'a', from_row, to_col + 'a', to_row, promotion_char);
	}
}


void BestMoveOutput(U16 best_move) {
	Square from = from_sqr(best_move);
	Square to = to_sqr(best_move);
	int from_col = from % 8;
	int from_row = -(from / 8) + 8;
	int to_col = to % 8;
	int to_row = -(to / 8) + 8;
	//printf("Eval after best move: %d\n", best_eval);
	U16 special_type = get_special_type(best_move);
	if (special_type == 0 || special_type == CASTLING || special_type == EN_PASSANT) {
		printf("bestmove %c%d%c%d\r\n", from_col + 'a', from_row, to_col + 'a', to_row);
	} else if (special_type == PROMOTION) {
		U16 promotion_type = get_promotion_type(best_move);
		char promotion_char = 'w';
		if (promotion_type == PROMOTE_QUEEN) {
			promotion_char = 'q';
		} else if (promotion_type == PROMOTE_ROOK) {
			promotion_char = 'r';
		} else if (promotion_type == PROMOTE_KNIGHT) {
			promotion_char = 'n';
		}
		else if (promotion_type == PROMOTE_BISHOP) {
			promotion_char = 'b';
		}
		printf("bestmove %c%d%c%d%c\r\n", from_col + 'a', from_row, to_col + 'a', to_row, promotion_char);
	}
}