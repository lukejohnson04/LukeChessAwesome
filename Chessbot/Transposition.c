#include "Transposition.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>


static int store_collisions=0;
static int retrievals=0;
static int retrieval_collisions=0;
static int hash_saves=0;
static int hash_entries=0;
int pawn_retrievals=0;
static int pawn_hash_collisions=0;
static int pawn_hits=0;


TT_Entry *tt;
TTP_Entry *ttp;


void TT_ClearDebugInfo() {
	store_collisions=0;
	retrievals=0;
	retrieval_collisions=0;
	hash_saves=0;
	pawn_retrievals=0;
	pawn_hash_collisions=0;
	pawn_hits=0;
}


void TT_DebugOutput() {
	printf("Had %d hash collisions out of %d saves\n", store_collisions, hash_saves);
	printf("Had %d retrieval collisions out of %d retrievals\n", retrieval_collisions, retrievals);
	printf("TT has %d entries\n", hash_entries);
}



void TranspositionTableInit() {
	if (tt) {
		free(tt);
	} if (ttp) {
		free(ttp);
	}
    U64 tt_size = TT_SIZE * sizeof(TT_Entry);
	tt = (TT_Entry*)malloc(tt_size);
    memset(tt, 0, tt_size);
    printf("Transposition table size: %lld Mb\n", tt_size/1000000);
    printf("Entries in table: %d\n", (int)TT_SIZE);
    printf("Sizeof TT_Entry: %llu\n", (long long unsigned int)sizeof(TT_Entry));

    U64 ttp_size = TTP_SIZE * sizeof(TTP_Entry);
    ttp = (TTP_Entry*)malloc(ttp_size);
    memset(ttp, 0, ttp_size);
    printf("Pawn hash table size: %lld Mb\n", ttp_size/1000000);
    printf("Entries in pawn hash table: %lld\n", TTP_SIZE);
    printf("Sizeof TTP_Entry: %llu\n", (long long unsigned int)sizeof(TTP_Entry));
}

void TranspositionTableTerminate() {
    free(ttp);
}


static const int cluster_size=5;

// inline void TT_SetEntry(TT_Entry tte, U64 hash) {
// 	int pvNode = TT_GetNodeType(&tte) == BOUND_EXACT;
// 	U32 stored_hash = (U32)(hash >> 32);

// 	for (int i=0; i<cluster_size; i++) {
// 		U64 key = (hash + i) & bb_mask;
// 		TT_Entry *iter = &tt[key];
// 		if (iter->key == 0 || iter->key == stored_hash || (pvNode && TT_GetNodeType(iter) != BOUND_EXACT) || tte.depth >= iter->depth) {
// 			*iter = tte;
// 		#ifdef DEBUG
// 			hash_saves++;
// 		#endif
// 			return;
// 		}		
// 	}
// #ifdef DEBUG
// 	store_collisions++;
// #endif
// }

inline void TT_SetEntry(TT_Entry tte, U64 hash) {
	U64 key = hash & bb_mask;
	TT_Entry *entry = &tt[key];
	int pvNode = TT_GetNodeType(&tte) == BOUND_EXACT;
	// we're overwriting nodes of the same key, which used to be pv nodes, with new bad data?
	TT_Entry *iter=entry;
	int cnt=cluster_size;
	U32 stored_hash = (U32)(hash >> 32);

	while (cnt--) {
		if (iter->key == 0 || iter->key == stored_hash || (pvNode && TT_GetNodeType(iter) != BOUND_EXACT) || tte.depth >= iter->depth) {
			entry = iter;
			goto save;
		}
		iter++;
	}
#ifdef DEBUG
	store_collisions++;
#endif
	return;
save:
#ifdef DEBUG
	hash_saves++;
#endif
	*entry = tte;
}

inline TT_Entry *TT_GetEntry(U64 hash) {
	assert(hash);
	U32 stored_hash = (U32)(hash >> 32);

	for (int i=0; i<cluster_size; i++) {
		U64 key = (hash + i) & bb_mask;
		TT_Entry *prev = &tt[key];

		if (prev->key == stored_hash) {
		#ifdef DEBUG
			retrievals++;
		#endif
			return prev;
		} else if (prev->key == 0) {
			return NULL;
		}
	}
#ifdef DEBUG
	//retrieval_collisions++;
#endif
	return NULL;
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
