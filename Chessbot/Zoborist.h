#pragma once
#include "Position.h"

// Note: You can take the hash of a previous position and very simply update it when making moves.
void ZHashInit();
// static inline U64 ZHash(Position* pos);
// U64 ZHashGetRand(PieceType pt, Color color, Square sqr);
// U64 ZHashGetRandCastle(int castle_type);
// U64 ZHashGetRandEnPassant(int file);
// U64 ZHashGetRandTurn();