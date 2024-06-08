#include "Transposition.h"
#include <stdlib.h>
#include <string.h>
#include <assert.h>


static int store_collisions=0;
static int retrievals=0;
static int retrieval_collisions=0;
static int hash_saves=0;
static int hash_entries=0;

static int pawn_retrievals=0;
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
    U64 tt_size = TT_SIZE * sizeof(TT_Entry);
	tt = (TT_Entry*)malloc(tt_size);
   	//tt = malloc(TT_SIZE * sizeof(TT_Entry));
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


	TT_Entry test_entry = CreateTTEntry(0ULL, MOVE_NONE, EVAL_NONE, DEPTH_NONE, DONT_EXIST, EVAL_NONE, 1);
	printf("Test entry is pv: %d\n", TT_GetNodeType(&test_entry) == BOUND_EXACT);
}

void TranspositionTableTerminate() {
    free(ttp);
}


static const int cluster_size=3;

void TT_SetEntry(TT_Entry tte) {
	U64 key = tte.key & bb_mask;
	TT_Entry *entry = &tt[key];
	int pvNode = TT_GetNodeType(&tte) == BOUND_EXACT;
	// we're overwriting nodes of the same key, which used to be pv nodes, with new bad data?
	TT_Entry *iter=entry;
	int cnt=cluster_size;

	while (cnt--) {
		if (iter->key == 0 || iter->key == tte.key || (pvNode && TT_GetNodeType(iter) != BOUND_EXACT) || tte.depth >= iter->depth) {
			entry = iter;
			goto save;
		}
		iter++;
	}
	// cnt = cluster_size;
	// iter=entry;
	// while (cnt--) {
	// 	// pv only and depth only
	// 	if (iter->key == 0 || tte.depth >= iter->depth) {
	// 		// if ((pvNode && (tte.depth >= iter->depth || TT_GetNodeType(iter) != BOUND_EXACT)) || (TT_GetNodeType(iter) != BOUND_EXACT && tte.depth >= iter->depth)) {
	// 		entry = iter;
	// 		goto save;
	// 		// }
	// 	}
	// 	// if (TT_GetNodeType(iter) == BOUND_EXACT) {
	// 	// 	iter++;
	// 	// 	continue;
	// 	// }

	// 	// if (iter->eval == EVAL_NONE || (iter->move == MOVE_NONE || iter->move == MOVE_NULL)) {
	// 	// 	entry = iter;
	// 	// 	goto save;
	// 	// }
	// 	// if (tte.depth >= iter->depth) {
	// 	// 	entry = iter;
	// 	// 	goto save;
	// 	// }
	// 	iter++;
	// }
	store_collisions++;
	return;
	// if (tte.eval == EVAL_NONE) {
	// 	return;
	// }
save:
	hash_saves++;
	*entry = tte;
}

inline void TT_SaveEntry(TT_Entry *entry, U64 key, int eval, U16 move, U8 depth, U8 type, int static_eval, int gen) {
	entry->key = key;
	entry->eval = eval;
	entry->move = move;
	entry->depth = depth;
	TT_SetType(entry, type);
	TT_SetNodeGen(entry, gen);
	entry->static_eval = static_eval;
}


TT_Entry *TT_GetEntry(U64 hash) {
	assert(hash);
	U64 key = hash & bb_mask;
	TT_Entry *prev = &tt[key];
	int cnt=cluster_size;
	while (cnt--) {
		if (prev->key == hash) {
			retrievals++;
			return prev;
		} else if (prev->key == 0ULL) {
			return NULL;
		}
		prev++;
	}
	retrieval_collisions++;
	return NULL;
}

// int TT_PositionSeenBefore(U64 hash) {
// 	U64 key = hash & bb_mask;
// 	int cnt=cluster_size;
// 	TT_Entry *prev=&tt[key];
// 	int found=0;
// 	while (cnt--) {
// 		if (prev->key == hash) {
// 			return 1;
// 		}
// 		prev++;
// 	}
// 	if (tt[key].key != 0) {
// 		retrieval_collisions++;
// 	}
//     return 0;
// }



TTP_Entry *TTP_GetEntry(U64 hash) {
	TTP_Entry *prev = &ttp[hash % TTP_SIZE];
	pawn_retrievals++;
	if (prev->key == hash) {
		return prev;
	}
	if (prev->key != 0) {
		pawn_hash_collisions++;
	}
    return NULL;
}

void TTP_SetEntry(U64 hash, int eval) {
	TTP_Entry n_entry;
	n_entry.key = hash;
	n_entry.eval = eval;
	ttp[hash & pawn_bb_mask] = n_entry;
}
