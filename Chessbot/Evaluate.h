#pragma once

#include "Position.h"
#define MAX(a,b) (((a)>(b))?(a):(b))
#define MIN(a,b) (((a)<(b))?(a):(b))

#define MAX_DEPTH 110


#define EVAL_DONT_EXIST 10000000
#define INF 9999999
#define INF_FLOOR (9999999 - MAX_DEPTH)

#define OPENING 0
#define MIDDLEGAME 1
#define ENDGAME 2

extern int evaluated_positions;

int get_piece_value(PieceType pt);
void EvalSystemInit();
int FlatEvaluate(Position *pos);
int GetGamestate(Position *pos);