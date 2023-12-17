#include "Transposition.h"
#include <stdlib.h>
#include <string.h>

int collisions=0;
TT_Entry *tt;

void TranspositionTableInit() {
    tt = malloc((TT_SIZE+1) * sizeof(TT_Entry));
    memset(tt, 0, TT_SIZE*sizeof(TT_Entry));
    U64 size = TT_SIZE;
    size *= (U64)sizeof(TT_Entry);
    printf("Transposition table size: %lld Mb\n", size/1000000);
    printf("Entries in table: %lld\n", TT_SIZE);
    printf("Sizeof TT_Entry: %llu\n", (long long unsigned int)sizeof(TT_Entry));
}

void TranspositionTableTerminate() {
    free(tt);
}
