#pragma once
#include "Zoborist.h"
#include "FindBestMove.h"


// 27 normally
// 22 debug
#define TRANS_BITS 22

#define TT_SIZE ((1ULL << TRANS_BITS))

static const U64 bb_mask = (1ULL << TRANS_BITS) - 1;


typedef enum {
	DONT_EXIST,
	FIN_NODE,						// Mates
	PV_NODE,						// Best move from previous, a < s < b
	CUT_NODE,						// There's a refutation that cuts the node. If this is the type, the move stored is the refutation
	ALL_NODE,						// 
	THREEFOLD_PLACEHOLDER,			// Parent recursive node currently being processed - used for three folds
} NodeType;


typedef struct {
	U64 key;
    int eval;
	U16 move;
	U8 depth;
	U8 type;
} TT_Entry;


static inline TT_Entry CreateTTEntry(U64 hash, U16 move, int eval, U8 depth, NodeType type) {
	TT_Entry res;
	res.key = hash;
	res.move = move;
	res.eval = eval;
	res.depth = depth;
	res.type = type;
	return res;
}



//extern SearchNode tt[TT_SIZE];
extern int collisions;
extern TT_Entry *tt;

void TranspositionTableInit();
void TranspositionTableTerminate();
// void TT_SetEntry(U64 hash, SearchNode node);
// SearchNode TT_GetEntry(U64 hash);
// int TT_PositionSeenBefore(U64 hash);

static inline void TT_SetEntry(TT_Entry node) {
	// if (tt[node.key & bb_mask].depth > node.depth) {
	// 	return;
	// }
    tt[node.key & bb_mask] = node;
}

static inline TT_Entry TT_GetEntry(U64 hash) {
    return tt[hash & bb_mask];
}

static inline int TT_PositionSeenBefore(U64 hash) {
    if (tt[hash & bb_mask].key == hash) {
        return 1;
    }
    if (tt[hash & bb_mask].key != 0) {
        collisions++;
    }
    return 0;
}
