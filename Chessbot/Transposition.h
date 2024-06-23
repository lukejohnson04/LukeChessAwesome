#pragma once
#include "Zoborist.h"
#include "FindBestMove.h"


#define TRANS_BITS 24
#define TT_SIZE ((1ULL << TRANS_BITS))

extern const U64 bb_mask;


typedef enum {
	DONT_EXIST,
	BOUND_EXACT,					// Best move from previous, a < s < b
	BOUND_LOWER,						// There's a refutation that cuts the node. If this is the type, the move stored is the refutation
	BOUND_UPPER
} NodeType;

#pragma pack(1)
struct TT_Entry {
	U64 key;
    int eval;
	U16 move;
	U8 depth;
	U8 flags;
};
struct TTP_Entry {
	U32 key;
	int eval;
};
#pragma pack()

typedef struct TT_Entry TT_Entry;
typedef struct TTP_Entry TTP_Entry;

// flags
// node type - 2 bits

// generation is stored as the global half move clock modulo some number

// for now though generation is just the actual search depth from the it deep func inner loop
NodeType TT_GetNodeType(TT_Entry *tte);
void TT_SetType(TT_Entry *tte, NodeType type);
// TT_Entry CreateTTEntry(U64 hash, U16 move, int eval, U8 depth, NodeType type);

inline int TT_IsHashSame(TT_Entry *tte, U64 hash) {
	// if (tte->key != (hash >> 32)) {
	// 	return 0;
	// }
	// if (tte->middle_key != (U8)((hash >> TRANS_BITS) & 255)) {
	// 	return 0;
	// }
	// return 1;
	return tte->key == hash;
}

void TranspositionTableInit();
// void TranspositionTableTerminate();


extern TT_Entry probe;
extern TT_Entry *TT_GetEntry(U64 hash);
// extern void TT_SetEntry(TT_Entry tte, U64 hash);
extern void TT_SetEntry(U64 hash, U16 move, int eval, U8 depth, NodeType type);
extern void TT_Probe(U64 hash);

// Pawn hash table
#define TRANS_PAWN_BITS 5
#define TTP_SIZE ((1ULL << TRANS_PAWN_BITS))
static const U64 pawn_bb_mask = ((1ULL << TRANS_PAWN_BITS)) - 1;

extern int pawn_retrievals;
TTP_Entry *TTP_GetEntry(U64 hash);
void TTP_SetEntry(U64 hash, int eval);

void TT_ClearDebugInfo();
void TT_DebugOutput();
double TT_GetFullness();
int TT_GetEntryCount();