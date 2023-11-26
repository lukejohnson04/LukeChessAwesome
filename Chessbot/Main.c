#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include "Board.h"
#include "Evaluate.h"
#include "c_array.h"
#include "Position.h"
#include "FindBestMove.h"

#define BYTE_TO_BINARY_PATTERN "%c%c%c%c%c%c%c%c"
#define BYTE_TO_BINARY(byte)  \
  ((byte) & 0x80 ? '1' : '0'), \
  ((byte) & 0x40 ? '1' : '0'), \
  ((byte) & 0x20 ? '1' : '0'), \
  ((byte) & 0x10 ? '1' : '0'), \
  ((byte) & 0x08 ? '1' : '0'), \
  ((byte) & 0x04 ? '1' : '0'), \
  ((byte) & 0x02 ? '1' : '0'), \
  ((byte) & 0x01 ? '1' : '0') 


static void processUCI(void);
static void processIsReady(void);


typedef struct {
	char* data;
	int len;
} Word;


Word getWord(char *data) {
	Word response = { NULL, 0 };
	int cmd_len = 0;
	while (data[cmd_len] != ' ' && data[cmd_len] != '\0') {
		cmd_len++;
	}

	response.data = data;
	response.data[cmd_len] = '\0';
	response.len = cmd_len - 1;
	return response;
}



// Steps to find best move
// 1. Calculate legal moves in position. Get evaluation of each of these
// and pick the top 3 moves with the best evaluation after 1 move.
// 2. For these 3 moves, find the best move for the opponent.

/*
int Evaluate(int depth) {
	int blackMaterial = 0;
	int whiteMaterial = 0;
	for (int i = 0; i < 8; i++) {
		for (int n = 0; n < 8; n++) {
			if (board[i][n] == 'k' || board[i][n] == 'K' || board[i][n] == '.') {
				continue;
			}
			int p = getPiece(board[i][n]);
			int val = PieceGetValue(p);
			if (board[i][n] >= 'a') {
				blackMaterial += val;
			}
			else {
				whiteMaterial += val;
			}
		}
	}
	return whiteMaterial - blackMaterial;
}
*/


void BestMoveOutput(U16 best_move) {
	U16 from = from_sqr(best_move);
	U16 to = to_sqr(best_move);
	int from_col = from % 8;
	int from_row = -(from / 8) + 8;
	int to_col = to % 8;
	int to_row = -(to / 8) + 8;
	//printf("Eval after best move: %d\n", best_eval);
	U16 special_type = get_special_type(best_move);
	if (special_type == 0 || special_type == CASTLING || special_type == EN_PASSANT) {
		printf("bestmove %c%d%c%d\r\n", from_col + 'a', from_row, to_col + 'a', to_row);
	} else if (special_type == PROMOTION) {
		U16 promotion_type = get_promotion_type(best_move);
		char promotion_char = 'w';
		if (promotion_type == PROMOTE_QUEEN) {
			promotion_char = 'q';
		} else if (promotion_type == PROMOTE_ROOK) {
			promotion_char = 'r';
		} else if (promotion_type == PROMOTE_KNIGHT) {
			promotion_char = 'n';
		}
		else if (promotion_type == PROMOTE_BISHOP) {
			promotion_char = 'b';
		}
		printf("bestmove %c%d%c%d%c\r\n", from_col + 'a', from_row, to_col + 'a', to_row, promotion_char);
	}
}


void ReadMoves(char* data) {

	char* it = data;
	int from;
	int to;

	int move_count = 0;

	Position position;
	PositionInit(&position);
	PositionInitStartPos(&position);


	while (*it != '0' && *it != '\0') {
		int from_col = it[0] - 'a';
		int from_row = -(it[1] - '8');
		from = from_row * 8 + from_col;
		int to_col = it[2] - 'a';
		int to_row = -(it[3] - '8');
		to = to_row * 8 + to_col;

		//printf("%d %d to %d %d", from_col, from_row, to_col, to_row);
		//moves[move_count++] = move;

		//PositionMakeMove(&pos, CreateMove(from,to));
		U16 move = CreateMove(from, to);
		if (it[4] == 'q' || it[4] == 'n' || it[4] == 'b' || it[4] == 'r') {
			// knight letter is n or k?
			if (it[4] == 'q') {
				move |= PROMOTE_QUEEN;
			}
			else if (it[4] == 'r') {
				move |= PROMOTE_ROOK;
			}
			else if (it[4] == 'n') {
				move |= PROMOTE_KNIGHT;
			}
			else if (it[4] == 'b') {
				move |= PROMOTE_BISHOP;
			}
			move |= PROMOTION;
			it++;
		} else {
			if (((position.castling_rights & WHITE_CASTLE_KINGSIDE) && from == e1 && to == g1) ||
				((position.castling_rights & WHITE_CASTLE_QUEENSIDE) && from == e1 && to == c1) ||
				((position.castling_rights & BLACK_CASTLE_KINGSIDE) && from == e8 && to == g8) ||
				((position.castling_rights & BLACK_CASTLE_QUEENSIDE) && from == e8 && to == c8)) {
				move |= CASTLING;
			}
			if (to == position.en_passant_square) {
				move |= EN_PASSANT;
			}
		}

		PositionMakeMove(&position, move);
		if (it[4] == '\0') {
			break;
		}
		it += 5;
	}
	
	
	/*CArray* moves = PositionGenerateMoves(&position, position.white_turn);
	printf("Pseudoe legal moves: %jd\n", moves->size);
	PositionRemoveIllegalMoves(&position, moves);
	printf("Legal moves: %jd\n", moves->size);
	/*int ind = rand() % moves->size;
	for (int i = 0; i < moves->size; i++) {
		U16 move = *(U16*)CArray_get(moves, i);
		U16 special = get_special_type(move);
		if (special == EN_PASSANT) {
			ind = i;
			printf("Special type: %d\n", special);
			break;
		}
	}
	
	
	U16 move = *(U16*)CArray_get(moves, 0);
	BestMoveOutput(move);
	CArray_terminate(moves);
	*/
	
	//BestMoveOutput(*(U16*)CArray_get(arr, rand() % arr->size));
	//printf("Legal moves: %jd\n", arr->size);
	
	SearchNode head = MiniMax(&position, 4, position.white_turn, -INF, INF);
	printf("Best move has eval: %d\n", head.eval);
	BestMoveOutput(head.move);
	
	//CArray arr;
	//GenerateMoves(pos, &arr);
	//printf("Turn %d\n", pos.current_turn);
	//archNode res = minimax(&pos, 12, -INF, INF);
	//int eval = FlatEvaluate(&pos);
	//printf("Eval: %d\n", res.eval);
	//PositionTerminate(&pos);
	//BestMoveOutput(res.move);
	//printf("positions calcualted: %d\n", positions_calculated);
	//positions_calculated = 0;
	//BoardReadMoves(gl_board, moves, move_count);
	// generate legal moves in the same place we read the previous moves from to save space
}


void debug() {
	return;
}

int main() {
	
	char input[1024];
	srand(time(NULL));

	// fix lol
	PositionSystemInit();
	
	while (true) {
		if (fgets(input, sizeof(input), stdin) == NULL) {
			break;
		}
		char* it = input;

		Word word = getWord(it);


		if (strncmp(it, "uci", word.len) == 0) {
			processUCI();
		}
		else if (strncmp(it, "isready", word.len) == 0) {
			processIsReady();
		}
		else if (strncmp(it, "quit", word.len) == 0) {
			break;
		}
		else if (strncmp(it, "position", word.len) == 0) {
			it += 9;
			if (strncmp(it, "startpos", 8) == 0) {
				it += 9;
				if (strncmp(it, "moves", 5) == 0) {
					it += 6;
				}
				ReadMoves(it);
				//else {
					//BoardInitStartPosition(gl_board);
					//bot_color = PIECE_WHITE;
				//}
					//FindBestMove(gl_board, bot_color, 10);
					//BestMoveOutput(best);
					//BoardOutputDebug(gl_board);
				//SearchNode best = minimax(gl_board, 8, bot_color, -INF, INF);
				//OutputMove(best.move);
				//printf("Eval: %d\n", best.eval);
				fflush(stdout);
			}
		}
		else if (strncmp(it, "debug", word.len) == 0) {
			debug();
			fflush(stdout);
		}
	}

	return 0;
}



static void processUCI(void) {
	printf("id name CraigEngine\r\n");
	printf("id author John\r\n");
	printf("uciok\r\n");
	fflush(stdout);
}

static void processIsReady(void) {
	printf("readyok\r\n");
	printf("info string I loaded\r\n");
	fflush(stdout);
}