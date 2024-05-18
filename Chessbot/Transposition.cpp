#include "Transposition.h"

#ifdef RELEASE
#define TT_SIZE 80000000 // ((1ULL << TRANS_BITS))
#else
#define TT_SIZE 1000000 // ((1ULL << TRANS_BITS))
#endif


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
   	tt = (TT_Entry*)malloc(TT_SIZE * sizeof(TT_Entry));
    memset(tt, 0, tt_size);
    printf("Transposition table size: %lu Mb\n", tt_size/1000000);
    printf("Entries in table: %ld\n", (S64)TT_SIZE);
    printf("Sizeof TT_Entry: %llu\n", (long long unsigned int)sizeof(TT_Entry));

    ttp = (TTP_Entry*)malloc((TTP_SIZE) * sizeof(TTP_Entry));
    memset(ttp, 0, TTP_SIZE*sizeof(TTP_Entry));
    U64 ttp_size = TTP_SIZE;
    ttp_size *= (U64)sizeof(TTP_Entry);
    printf("Pawn hash table size: %lu Mb\n", ttp_size/1000000);
    printf("Entries in pawn hash table: %lld\n", TTP_SIZE);
    printf("Sizeof TTP_Entry: %llu\n", (long long unsigned int)sizeof(TTP_Entry));

	TT_Entry test_entry = CreateTTEntry(0ULL, MOVE_NONE, EVAL_NONE, DEPTH_NONE, DONT_EXIST, MOVE_TYPE_NONE, 0, 1);
	printf("Test entry is pv: %d\n", TT_IsPvNode(&test_entry));
}

void TranspositionTableTerminate() {
    //free(tt);
    free(ttp);
}


static const int cluster_size=3;

void TT_SetEntry(TT_Entry tte) {
	TT_Entry *entry = &tt[tte.key % TT_SIZE];
	int pvNode = TT_IsPvNode(&tte);
	// we're overwriting nodes of the same key, which used to be pv nodes, with new bad data?
	TT_Entry *iter=entry;
	int cnt=cluster_size;
	while (cnt--) {
		// pv only and depth only
		if (iter->key == 0 || iter->key == tte.key) {
			entry = iter;
			goto save;
		} if (iter->eval == EVAL_NONE || (iter->move == MOVE_NONE || iter->move == MOVE_NULL)) {
			entry = iter;
			goto save;
		}
		if (TT_IsPvNode(iter)) {
			iter++;
			continue;
		}
		if (tte.depth >= iter->depth) {
			entry = iter;
			goto save;
		}
		iter++;
	}
	if (tte.eval == EVAL_NONE) {
		return;
	}
	store_collisions++;
	goto save;
	// second round - choose which to replace
	// iter = entry;
	// cnt = cluster_size;
	// while(cnt--) {
	// 	if (pvNode || (tte.depth >= iter->depth && !TT_IsPvNode(iter))) {
	// 		entry = iter;
	// 		goto save;
	// 	}
	// 	iter++;
	// }

	return;
save:
	//printf()
	if (TT_IsPvNode(entry)) {
		printf("FUCKFUCKFUCKFUCK\n");
	}
	hash_saves++;
	*entry = tte;
}

void TT_SaveEntry(TT_Entry *entry, U64 key, int eval, U16 move, U8 depth, U8 type, int pvNode, int static_eval, int gen) {
	entry->key = key;
	entry->eval = eval;
	entry->move = move;
	entry->depth = depth;
	TT_SetType(entry, type);
	TT_SetPvNode(entry, pvNode);
	TT_SetNodeGen(entry, gen);
	entry->static_eval = static_eval;
}


TT_Entry *TT_GetEntry(U64 hash) {
	assert(hash);
	TT_Entry *prev = &tt[hash % TT_SIZE];
	int cnt=cluster_size;
	int collision=1;
	while (cnt--) {
		if (prev->key == hash) {
			retrievals++;
			return prev;
		} if (prev->key == 0){
			collision = 0;
		}
		prev++;
	}
	retrieval_collisions+=collision;
	return NULL;
}

int TT_PositionSeenBefore(U64 hash) {
    if (tt[hash % TT_SIZE].key == hash) {
        return 1;
    }
    if (tt[hash % TT_SIZE].key != 0) {
        retrieval_collisions++;
    }
    return 0;
}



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
	ttp[hash % TTP_SIZE] = n_entry;
}
