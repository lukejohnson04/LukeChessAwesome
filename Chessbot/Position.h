#pragma once
#include <stdint.h>
#include <string.h>
#include "Bitboard.h"
#include "Types.h"
#include <inttypes.h>

static inline void AddMove(Moves* moves, U16 move) {
	moves->moves[moves->count++] = move;
}

static inline void RemoveMove(Moves* moves, int index) {
	moves->moves[index] = moves->moves[--moves->count];
}

static inline void SwapMove(Moves* moves, int index1, int index2) {
	U16 temp = moves->moves[index1];
	moves->moves[index1] = moves->moves[index2];
	moves->moves[index2] = temp;
}


void DebugMoves(Moves moves);


// Board state linked list
typedef struct PositionState {
	U64 hash;
	U64 hash_pawns;
	U64 blockers_for_king[2];
	U16 king_squares[2];
	U16 en_passant_square;
	U16 last_move;
	PieceType captured_piece;
	
	int captured;
	int is_check;
	int castling_rights;
	int castled;
	int flag_generated_control[2];
	int static_eval;
	U64 control[2];
} PositionState;


static inline void MakeState(PositionState *st) {
	memset(st, 0, sizeof(PositionState));
	st->static_eval = EVAL_NONE;
}



typedef struct {
	U8 board[64];

	U64 pieceBB[7];
	U64 colorBB[2];
	U8 piece_count[8*2];
	int piece_count_total;
	Color turn;
	
	U16 king_squares[2];
	
	PositionState states[512];
	PositionState* st;

	U16 halfmove_clock;
	U16 fullmove_counter;

	int ply;
} Position;


static inline int IsRepitition(Position *position, int count) {
	int occ=1;
	for (int ply = position->turn; ply<position->ply; ply += 2) {
		if (position->st->hash == position->states[ply].hash) {
			occ++;
			if (occ >= count) {
				return 1;
			}
		}
	}
	return 0;
}

void DebugOutputPosition(Position *pos);
static inline int IsRepititionWithinSearch(Position *position, int start_ply) {
	int ply = start_ply;
	while (ply < position->ply) {
		if (position->st->hash == position->states[ply].hash) {
			// DebugOutputPosition(position);
			return 1;
		}
		ply++;
	}
	return 0;
}

void RecalculateControlSquares(Position *pos);
U64 PositionGetControlBB(Position *position, Color turn);

U64 Pieces(Position *position, PieceType pt, Color color);

U64 attackers_to_col(Position* position, U16 target, U64 occupied, Color color);
U64 attackers_to(Position* position, U16 target, U64 occupied);

int does_piece_attack_square(Position* position, PieceType pt, U16 piece_pos, U16 target);
int does_piece_attack_bb(Position* position, PieceType pt, U16 piece_pos, U64 target);

void PositionSystemInit();
void PositionInit(Position* pos);
void PositionInitStartPos(Position* pos);
void PositionLoadFen(Position* pos, const char* fen);
U64 PositionCalculateHashAfterMove(Position *pos, U16 move);

void GenerateKnightMoves(Position* position, U16 piece_pos, Color turn, Moves* moves);

Moves PositionGenerateMoves(Position* position, Color turn, MoveType type);
void PositionRemoveIllegalMoves(Position* position, Moves* moves);
int PositionIsCheck(Position* position, Color turn);
void PositionMakeMove(Position* pos, U16 move);
void PositionUnmakeMove(Position* pos);
void PositionMakeNullMove(Position* pos);
void PositionUnmakeNullMove(Position* pos);


void DebugOutputPosition(Position *pos);

int IsMoveLegal(Position* position, U16 move);


static inline PieceType PositionGetPiece(Position* position, U16 square) {
	return position->board[square] & 7;
}

static inline Color PositionGetColor(Position* position, U16 square) {
	return position->board[square] >> 4;
}

// ok this should DEF be an array lmfao
static inline U64 GenKingAttacksBB(U64 king_bb) {
	if ((king_bb & FileHBB) == 0) {
		king_bb |= (king_bb << 1);
	} if ((king_bb & FileABB) == 0) {
		king_bb |= (king_bb >> 1);
	}
	king_bb |= (king_bb << 8);
	king_bb |= (king_bb >> 8);
	return king_bb;
}

void PositionSwitchTurn(Position *pos);
void PositionMakeNullMove(Position *pos);
void PositionUnmakeNullMove(Position *pos);
U64 CalculateBlockers(Position* pos, Color color);

int aligned(U16 sq1, U16 sq2);

extern char num_squares_to_edge[64][8];
extern U64 BetweenBB[64][64];
extern U64 piece_attacks[7][64];
extern U64 PawnControlBB[2][64];

extern const char startpos_fen[];
//extern char bishop_control_map[64];
//extern char queen_control_map[64];

U64 IncrementHash(Position* pos, U64 hash, U16 move);

int IsPseudoLegal(Position *position, U16 move);

int StaticExchangeEvaluation(Position *pos, U16 move, Color turn);