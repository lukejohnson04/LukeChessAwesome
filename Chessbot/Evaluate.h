#pragma once

#include "Position.h"
#define MAX(a,b) (((a)>(b))?(a):(b))

#define INF 9999999

void EvalSystemInit();
int FlatEvaluate(Position *pos);

int positions_calculated;