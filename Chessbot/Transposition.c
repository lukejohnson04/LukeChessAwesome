#include "Transposition.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>


static int store_collisions=0;
static int unstored_entries=0;
static int retrievals=0;
static int retrieval_collisions=0;
static int hash_saves=0;
int pawn_retrievals=0;
static int pawn_hash_collisions=0;
static int pawn_hits=0;
static int entries=0;

const U64 bb_mask = ((1ULL << TRANS_BITS) - 1);

TT_Entry *tt=NULL;
TTP_Entry *ttp=NULL;


void TT_ClearDebugInfo() {
	store_collisions=0;
	retrievals=0;
	retrieval_collisions=0;
	hash_saves=0;
	pawn_retrievals=0;
	pawn_hash_collisions=0;
	pawn_hits=0;
	unstored_entries=0;
}


void TT_DebugOutput() {
	printf("Transposition table is %f full\n",TT_GetFullness()*100.0);
	printf("%d entries\n",TT_GetEntryCount());
	printf("Had %d hash collisions out of %d saves\n", store_collisions, hash_saves);
	printf("Had %d retrieval collisions out of %d retrievals\n", retrieval_collisions, retrievals);
	printf("Had %d unstored entries due to collisions in entire cluster\n", unstored_entries);
}


// void TranspositionTableTerminate() {
// 	entries=0;
// 	if (tt) {
// 		free(tt);
// 	} if (ttp) {
// 		free(ttp);
// 	}
// }

void TranspositionTableInit() {
	entries=0;
	U64 tt_size = TT_SIZE * sizeof(TT_Entry);
	if (tt == NULL) {
		tt = (TT_Entry*)malloc(tt_size);
	}
    memset(tt, 0, tt_size);

	U64 ttp_size = TTP_SIZE * sizeof(TTP_Entry);
	if (ttp == NULL) {
		ttp = (TTP_Entry*)malloc(ttp_size);
	}
    memset(ttp, 0, ttp_size);

#ifdef DEBUG
    printf("Transposition table size: %.1f Mb\n", ((double)tt_size)/1000000.0);
    printf("Entries in table: %d\n", (int)TT_SIZE);
    printf("Sizeof TT_Entry: %llu\n", (long long unsigned int)sizeof(TT_Entry));
    printf("Pawn hash table size: %.1f Mb\n", ((double)ttp_size)/1000000.0);
    printf("Entries in pawn hash table: %lld\n", TTP_SIZE);
    printf("Sizeof TTP_Entry: %llu\n", (long long unsigned int)sizeof(TTP_Entry));
#endif
}


static const int cluster_size=3;

inline void TT_SetEntry(U64 hash, U16 move, int eval, U8 depth, NodeType type) {
	TT_Entry *entry;
	for (int i=0; i<cluster_size; i++) {
		U64 key = (hash+i) & bb_mask;
		entry = &tt[key];
		if (TT_GetNodeType(entry) == BOUND_EXACT && type != BOUND_EXACT) {
			continue;
		}
		if (entry->key==0) {
			entries++;
			hash_saves++;
			goto save;
		} if (TT_IsHashSame(entry,hash)) {
			hash_saves++;
			goto save;
		} if (depth >= entry->depth) {
			hash_saves++;
			goto save;
		}
	}
	unstored_entries++;
	return;
save:
	entry->key = hash;
	entry->move = move;
	entry->eval = eval;
	entry->depth = depth;
	TT_SetType(entry,type);
}

inline TT_Entry *TT_GetEntry(U64 hash) {
	for (int i=0; i<cluster_size; i++) {
		U64 key = (hash+i) & bb_mask;
		TT_Entry *entry = &tt[key];
		if (TT_IsHashSame(entry,hash)) {
			retrievals++;
			return entry;
		}
	}
	return NULL;
}

TT_Entry probe;
inline void TT_Probe(U64 hash) {
	// probe = tt[hash & bb_mask];
}

TTP_Entry *TTP_GetEntry(U64 hash) {
	U64 key = hash & pawn_bb_mask;
	TTP_Entry *prev = &ttp[key];
#ifdef DEBUG
	pawn_retrievals++;
#endif
	if (prev->key == (hash >> 32)) {
		return prev;
	}	
#ifdef DEBUG
	if (prev->key != 0) {
		pawn_hash_collisions++;
	}
#endif
    return NULL;
}

void TTP_SetEntry(U64 hash, int eval) {
	TTP_Entry n_entry;
	n_entry.key = (U32)(hash >> 32);
	n_entry.eval = eval;
	ttp[hash & pawn_bb_mask] = n_entry;
}

double TT_GetFullness() {
	return (double)entries / (double)(TT_SIZE);
}

int TT_GetEntryCount() {
	return entries;
}

NodeType TT_GetNodeType(TT_Entry *tte) {
	return (NodeType)(tte->flags & 3);
}

void TT_SetType(TT_Entry *tte, NodeType type) {
	tte->flags = 0;
	tte->flags |= (int)type;
}

// void CreateTTEntry(U64 hash, U16 move, int eval, U8 depth, NodeType type) {
// 	TT_Entry res;
// 	res.key = hash;
// 	// res.key = (U32)(hash >> 32);
// 	// res.middle_key = (U8)((hash >> TRANS_BITS) & 255);
// 	res.move = move;
// 	res.eval = eval;
// 	res.depth = depth;
// 	res.flags = 0;
// 	TT_SetType(&res, type);
// 	return res;
// }
