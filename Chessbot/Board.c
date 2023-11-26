#include "Board.h"
#include "Piece.h"
#include "Move.h"
#include <ctype.h>

char piece_to_char_debug(int piece) {
	int cp = piece & RAW_PIECE_DATA;
	char val = '.';
	/*switch (cp) {
	case PIECE_NONE:
		break;
	case PIECE_BISHOP:
		val = 'B';
		break;
	case PIECE_PAWN:
		val = 'P';
		break;
	case PIECE_KING:
		val = 'K';
		break;
	case PIECE_KNIGHT:
		val = 'N';
		break;
	case PIECE_QUEEN:
		val = 'Q';
		break;
	case PIECE_ROOK:
		val = 'R';
		break;
	}
	if (piece & PIECE_BLACK) {
		val = tolower(val);
	}
	*/
	return val;
}

void BoardOutputDebug(char board[][8]) {
	printf("\n");
	for (int i = 7; i >= 0; i--) {
		for (int n = 0; n < 8; n++) {
			printf("%c", piece_to_char_debug(board[i][n]));
		}
		printf("\n");
	}
}



void BoardInitStartPosition(char board[][8]) {
	/*memset(board, PIECE_NONE, 64);
	for (int i = 0; i < 8; i++) {
		board[1][i] = PIECE_PAWN | PIECE_WHITE;
		board[6][i] = PIECE_PAWN | PIECE_BLACK;
	}
	board[0][0] = PIECE_ROOK | PIECE_WHITE;
	board[0][1] = PIECE_KNIGHT | PIECE_WHITE;
	board[0][2] = PIECE_BISHOP | PIECE_WHITE;
	board[0][3] = PIECE_QUEEN | PIECE_WHITE;
	board[0][4] = PIECE_KING | PIECE_WHITE;
	board[0][5] = PIECE_BISHOP | PIECE_WHITE;
	board[0][6] = PIECE_KNIGHT | PIECE_WHITE;
	board[0][7] = PIECE_ROOK | PIECE_WHITE;

	board[7][0] = PIECE_BLACK | PIECE_ROOK;
	board[7][1] = PIECE_BLACK | PIECE_KNIGHT;
	board[7][2] = PIECE_BLACK | PIECE_BISHOP;
	board[7][3] = PIECE_BLACK | PIECE_QUEEN;
	board[7][4] = PIECE_BLACK | PIECE_KING;
	board[7][5] = PIECE_BLACK | PIECE_BISHOP;
	board[7][6] = PIECE_BLACK | PIECE_KNIGHT;
	board[7][7] = PIECE_BLACK | PIECE_ROOK;
	*/
}



void BoardMakeMove(char board[][8], Move move) {
	int to_col = move.to / 8;
	int to_row = move.to % 8;
	board[move.to/8][move.to%8] = board[move.from/8][move.from%8];
	board[move.from/8][move.from%8] = 0;
}


void BoardReadMoves(char board[][8], Move* move, int count) {
	for (int i = 0; i < count; i++) {
		BoardMakeMove(board, move[i]);
	}
}