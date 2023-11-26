#pragma once
#include <stdint.h>
#include "c_array.h"


typedef struct {
	char from;
	char to;
} Move;


void OutputMove(Move move);
void GenerateLegalMoves(char board[], int piece_color, CArray *arr);