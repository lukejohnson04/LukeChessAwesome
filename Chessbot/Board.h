#pragma once
#include "Move.h"

// Board is char[8][8]

char piece_to_char_debug(int piece);
void BoardOutputDebug(char board[][8]);

void BoardInitStartPosition(char board[][8]);
void BoardMakeMove(char board[][8], Move move);
void BoardReadMoves(char board[][8], Move* move, int count);