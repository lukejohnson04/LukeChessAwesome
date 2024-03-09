#pragma once
#include "Position.h"

// Note: You can take the hash of a previous position and very simply update it when making moves.
void ZHashInit();
constexpr U64 ZHash(Position* pos);
constexpr U64 ZHashGetRand(PieceType pt, Color color, Square sqr);
constexpr U64 ZHashGetRandCastle(int castle_type);
constexpr U64 ZHashGetRandEnPassant(int file);
constexpr U64 ZHashGetRandTurn();