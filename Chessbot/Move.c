#include "Move.h"
#include "Board.h"
#include "Piece.h"
#include "c_array.h"

// 0 if blocked by own piece, 1 if can move freely, 2 if its a capture
static int CanMoveToSquare(int startSquare, int toSquare, int piece_color, char board[]) {
	if (board[toSquare] & piece_color) {
		return 0;
	} if (board[toSquare] == PIECE_NONE) {
		return 1;
	}
	return 2;
}



void GenerateAllMoves(char board[], int piece_color, CArray* arr);
void GenerateLegalMoves(char board[], int piece_color, CArray* arr);


static struct Move {
	char from;
	char to;
};

// don't actually need to pass piece color this could be refactored
void GenerateSlidingMoves(int startSquare, int piece_color, char board[], CArray* arr) {
	int left_wall = startSquare - (startSquare % 8);
	int right_wall = left_wall + 7;
	int bottom_wall = startSquare % 8;
	int top_wall = bottom_wall + 56;

	// horizontal
	for (int toSquare = startSquare - 1; toSquare >= left_wall; toSquare--) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	} for (int toSquare = startSquare + 1; toSquare <= right_wall; toSquare++) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
	// vertical
	for (int toSquare = startSquare + 8; toSquare <= top_wall; toSquare += 8) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
	for (int toSquare = startSquare - 8; toSquare >= bottom_wall; toSquare -= 8) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
}


void OutputMove(Move move) {
	int from_col = move.from % 8;
	int from_row = move.from / 8 + 1;
	int to_col = move.to % 8;
	int to_row = move.to / 8 + 1;
	printf("bestmove %c%d%c%d\r\n", from_col + 'a', from_row, to_col + 'a', to_row);
}


void RemoveIllegals(char board[], int piece_color, CArray* arr) {
	// remove illegal moves
	// comically slow lol
	//BoardOutputDebug(board);
	CArray responses;
	CArray_init(&responses, sizeof(Move));
	for (int i = 0; i < arr->size; i++) {
		//memcpy(dummy_board, board, sizeof(char) * 64);
		//BoardOutputDebug(dummy_board);
		Move mv = *(Move*)CArray_get(arr, i);
		int enemy_move_count = 0;
		char temp = board[mv.to];
		board[mv.to] = board[mv.from];
		board[mv.from] = PIECE_NONE;
		GenerateAllMoves(board, OPP_PIECE(piece_color), &responses);
		//BoardOutputDebug(dummy_board);
		//printf("%d ", enemy_move_count);
		for (int n = 0; n < responses.size; n++) {
			if (board[(*(Move*)CArray_get(&responses,n)).to] == (PIECE_KING | piece_color)) {
				CArray_remove(arr, i);
				i--;
				
				break;
			}
		}
		board[mv.from] = board[mv.to];
		board[mv.to] = temp;
		CArray_clear(&responses);
	}
	CArray_terminate(&responses);
}

void GenerateDiagonalMoves(int startSquare, int piece_color, char board[], CArray *arr) {
	// upleft
	// steps to left
	int steps_to_left = 0;
	int it = startSquare;
	for (int toSquare = startSquare+7; (toSquare%8 < startSquare%8) && toSquare <= 63; toSquare += 7) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
	// upright
	for (int toSquare = startSquare + 9; (toSquare % 8 > startSquare % 8) && toSquare <= 63; toSquare += 9) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
	// downleft
	for (int toSquare = startSquare - 9; (toSquare % 8 < startSquare % 8) && toSquare >= 0; toSquare -= 9) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
	// downright
	for (int toSquare = startSquare - 7; (toSquare % 8 > startSquare % 8) && toSquare >= 0; toSquare -= 7) {
		if (board[toSquare] & piece_color) {
			break;
		}
		Move move = { startSquare, toSquare };
		CArray_push_back(arr, &move);
		// hit a piece
		if (board[toSquare] != PIECE_NONE) {
			break;
		}
	}
}

void GenerateLegalMoves(char board[], int piece_color, CArray *arr) {
	GenerateAllMoves(board, piece_color, arr);
	RemoveIllegals(board, piece_color, arr);
}

void GenerateAllMoves(char board[], int piece_color, CArray* arr) {
	/*
	int move_count = 0;
	for (int startSquare = 0; startSquare < 64; startSquare++) {
		// Can optimize to switch
		if (!(piece_color & board[startSquare])) {
			//char c = piece_to_char_debug(board[startSquare]);
			//printf("%c ",c);
			continue;
		}
		int piece = board[startSquare] & RAW_PIECE_DATA;
		if (piece == PIECE_ROOK || piece == PIECE_QUEEN) {
			GenerateSlidingMoves(startSquare, piece_color, board, arr);
		} if (piece == PIECE_BISHOP || piece == PIECE_QUEEN) {
			GenerateDiagonalMoves(startSquare, piece_color, board, arr);
		} if (piece == PIECE_PAWN) {
			if (piece_color == PIECE_BLACK) {
				if (startSquare / 8 == 6 && board[startSquare - 16] == PIECE_NONE && board[startSquare - 8] == PIECE_NONE) {
					Move move = { startSquare, startSquare - 16 };
					CArray_push_back(arr, &move);
				} if (board[startSquare - 8] == PIECE_NONE) {
					Move move = { startSquare, startSquare - 8 };
					CArray_push_back(arr, &move);
				} if (startSquare % 8 != 7 && board[startSquare - 7] != PIECE_NONE && !(board[startSquare - 7] & piece_color)) {
					Move move = { startSquare, startSquare - 7 };
					CArray_push_back(arr, &move);
				} if (startSquare % 8 != 0 && board[startSquare - 9] != PIECE_NONE && !(board[startSquare - 9] & piece_color)) {
					Move move = { startSquare, startSquare - 9 };
					CArray_push_back(arr, &move);
				}
			}
			else if (piece_color == PIECE_WHITE) {
				if (startSquare / 8 == 1 && board[startSquare + 8] == PIECE_NONE && board[startSquare + 16] == PIECE_NONE) {
					Move move = { startSquare, startSquare + 16 };
					CArray_push_back(arr, &move);
				} if (board[startSquare + 8] == PIECE_NONE) {
					Move move = { startSquare, startSquare + 8 };
					CArray_push_back(arr, &move);
				} if (startSquare % 8 != 0 && board[startSquare + 7] != PIECE_NONE && !(board[startSquare + 7] & piece_color)) {
					Move move = { startSquare, startSquare + 7 };
					CArray_push_back(arr, &move);
				} if (startSquare % 8 != 7 && board[startSquare + 9] != PIECE_NONE && !(board[startSquare + 9] & piece_color)) {
					Move move = { startSquare, startSquare + 9 };
					CArray_push_back(arr, &move);
				}
			}
		} if (piece == PIECE_KNIGHT) {
			// clockwise from left to right
			// +6, +15, +17, +10, -6, -15, -17, -10
			char KnightMoves[8];
			int legal_moves = 0;
			int toSquare;
			
			toSquare = startSquare + 6;
			if (toSquare <= 63 && toSquare % 8 < startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare + 15;
			if (toSquare <= 63 && toSquare % 8 < startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare + 17;
			if (toSquare <= 63 && toSquare % 8 > startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare + 10;
			if (toSquare <= 63 && toSquare % 8 > startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			
			toSquare = startSquare - 6;
			if (toSquare >= 0 && toSquare % 8 > startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare - 15;
			if (toSquare >= 0 && toSquare % 8 > startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare - 17;
			if (toSquare >= 0 && toSquare % 8 < startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
			toSquare = startSquare - 10;
			if (toSquare >= 0 && toSquare % 8 < startSquare % 8) {
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
		} if (piece == PIECE_KING) {
			int toSquare;
			if (startSquare % 8) {
				toSquare = startSquare - 1;
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
				// downleft
				if (startSquare / 8) {
					toSquare = startSquare - 9;
					if ((board[toSquare] & piece_color) == 0) {
						Move move = { startSquare, toSquare };
						CArray_push_back(arr, &move);
					}
				}
				// upleft
				if (startSquare / 8 != 7) {
					toSquare = startSquare + 7;
					if ((board[toSquare] & piece_color) == 0) {
						Move move = { startSquare, toSquare };
						CArray_push_back(arr, &move);
					}
				}
			} if (startSquare % 8 != 7) {
				toSquare = startSquare + 1;
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
				// downright
				if (startSquare / 8) {
					toSquare = startSquare - 7;
					if ((board[toSquare] & piece_color) == 0) {
						Move move = { startSquare, toSquare };
						CArray_push_back(arr, &move);
					}
				}
				// upright
				if (startSquare / 8 != 7) {
					toSquare = startSquare + 9;
					if ((board[toSquare] & piece_color) == 0) {
						Move move = { startSquare, toSquare };
						CArray_push_back(arr, &move);
					}
				}
			} if (startSquare / 8) {
				toSquare = startSquare - 8;
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			} if (startSquare / 8 != 7) {
				toSquare = startSquare + 8;
				if ((board[toSquare] & piece_color) == 0) {
					Move move = { startSquare, toSquare };
					CArray_push_back(arr, &move);
				}
			}
		}
	}
	*/
}
