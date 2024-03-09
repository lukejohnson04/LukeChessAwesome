#pragma once


int get_piece_value(PieceType pt);
void EvalSystemInit();
int FlatEvaluate(Position *pos);
int GetGamestate(Position *pos);