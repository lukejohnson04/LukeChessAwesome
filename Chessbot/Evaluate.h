#pragma once

#include "Position.h"
#define MAX(a,b) (((a)>(b))?(a):(b))
#define MIN(a,b) (((a)<(b))?(a):(b))


#define OPENING 0
#define MIDDLEGAME 1
#define ENDGAME 2

extern int evaluated_positions;

int get_piece_value(PieceType pt);
void EvalSystemInit();
extern inline int FlatEvaluate(Position *pos);
int GetGamestate(Position *pos);