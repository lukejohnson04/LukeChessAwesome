#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>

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
	char fen[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
	PositionLoadFen(&position, fen, strlen(fen));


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

	//DebugOutputBB(position.blockers_for_king[WHITE]);
	//DebugOutputBB(position.blockers_for_king[BLACK]);
	int maximizing = position.turn == WHITE ? 1 : 0;
	SearchNode head = MiniMax(&position, 6, maximizing, -INF, INF);
	printf("Best move has eval: %d\n", head.eval);
	BestMoveOutput(head.move);
}


void debug() {
	Position pos;
	char startpos_fen[] = "2k5/3b4/4n3/2Q5/K5B1/8/8/8 b - - 0 1";
	//PositionMakeMove(&pos, CreateMove(e2, e4));
	PositionLoadFen(&pos, startpos_fen, strlen(startpos_fen));
	Moves moves = PositionGenerateMoves(&pos, pos.turn);
	PositionRemoveIllegalMoves(&pos, &moves);
	DebugMoves(moves);
	//Perft(&pos, 1);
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
		else if (strncmp(it, "perft", word.len) == 0) {
			int depth = 0;
			it += 6;
			int ind = 0;
			while (it[ind] != '\n' && it[ind] != '\0' && it[ind] != ' ') {
				depth *= 10;
				depth += it[ind] - '0';
				ind++;
			}
			Position pos;
			char startpos_fen[] = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
			char pos2_fen[] = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - ";
			char pos3_fen[] = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - ";
			char pos4_fen[] = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
			char pos5_fen[] = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
			char debug_fen[] = "rnq2k1r/pp2bppp/2p5/8/P1B5/8/1PP1NnPP/RNBQK2R b KQ - 0 9";
			char en_passant_forced_fen[] = "8/8/7p/5K1k/6Pp/7P/8/8 b - g3 0 1";
			
			PositionLoadFen(&pos, startpos_fen, strlen(startpos_fen));
			//PositionMakeMove(&pos, CreateMove(d7, c8) | PROMOTION | PROMOTE_QUEEN);
			
			Perft(&pos, depth);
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