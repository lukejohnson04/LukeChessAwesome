#pragma once
#include "Zoborist.h"
#include "FindBestMove.h"


// 27 normally
// 22 debug
#define TRANS_BITS 28
#define TT_SIZE ((1ULL << TRANS_BITS))

static const U64 bb_mask = (1ULL << TRANS_BITS) - 1;


typedef enum {
	DONT_EXIST,
	BOUND_EXACT,					// Best move from previous, a < s < b
	BOUND_LOWER,						// There's a refutation that cuts the node. If this is the type, the move stored is the refutation
	BOUND_UPPER
} NodeType;

#pragma pack(1)
struct TT_Entry {
	U32 key;
    int eval;
	//int static_eval;
	U16 move;
	U8 depth;
	U8 flags;
};
struct TTP_Entry {
	U64 key;
	int eval;
};
#pragma pack()

typedef struct TT_Entry TT_Entry;
typedef struct TTP_Entry TTP_Entry;

// flags
// generation - 5 bits
// pv node - 1 bits
// node type - 2 bits

// generation is stored as the global half move clock modulo some number

// for now though generation is just the actual search depth from the it deep func inner loop

static inline int TT_GetNodeGen(TT_Entry *tt) {
	return (tt->flags >> 5);
}

static inline void TT_SetNodeGen(TT_Entry *tt, int gen) {
	tt->flags &= 7;
	tt->flags |= (gen << 3);
}

static inline NodeType TT_GetNodeType(TT_Entry *tt) {
	return (NodeType)(tt->flags & 3);
}

static inline void TT_SetType(TT_Entry *tt, NodeType type) {
	tt->flags &= ~3;
	tt->flags |= (int)type;
}

static inline TT_Entry CreateTTEntry(U64 hash, U16 move, int eval, U8 depth, int static_eval, NodeType type, int gen) {
	TT_Entry res;
	res.key = (U32)(hash >> 32);
	res.move = move;
	res.eval = eval;
	res.depth = depth;
	// res.static_eval = static_eval;
	res.flags = 0;
	TT_SetType(&res, type);
	TT_SetNodeGen(&res, gen);
	return res;
}


void TranspositionTableInit();
void TranspositionTableTerminate();

void TT_SetEntry(TT_Entry tte, U64 hash);
TT_Entry *TT_GetEntry(U64 hash);
// int TT_PositionSeenBefore(U64 hash);


// Pawn hash table
#define TRANS_PAWN_BITS 25
#define TTP_SIZE ((1ULL << TRANS_PAWN_BITS))
static const U64 pawn_bb_mask = ((1ULL << TRANS_PAWN_BITS)) - 1;


TTP_Entry *TTP_GetEntry(U64 hash);
void TTP_SetEntry(U64 hash, int eval);

void TT_ClearDebugInfo();
void TT_DebugOutput();