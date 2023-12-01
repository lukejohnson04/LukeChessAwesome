#pragma once
#include "Position.h"

// Note: You can take the hash of a previous position and very simply update it when making moves.
void ZHashInit();
U64 ZHash(Position* pos);
U64 ZHashApplyMove(Position *pos, U64 hash, U16 move);
U64 ZHashGetRand(PieceType pt, Color color, U16 sqr);
U64 ZHashGetRandCastle(int castle_type);
U64 ZHashGetRandEnPassant(int file);
U64 ZHashGetRandTurn();