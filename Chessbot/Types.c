#include "Types.h"

void output_move_str(U16 move) {
	U16 from = from_sqr(move);
	U16 to = to_sqr(move);
	int from_col = from % 8;
	int from_row = -(from / 8) + 8;
	int to_col = to % 8;
	int to_row = -(to / 8) + 8;
	//printf("Eval after best move: %d\n", best_eval);
	U16 special_type = get_special_type(move);
	if (special_type == 0 || special_type == CASTLING || special_type == EN_PASSANT) {
		printf("%c%d%c%d", from_col + 'a', from_row, to_col + 'a', to_row);
	} else if (special_type == PROMOTION) {
		U16 promotion_type = get_promotion_type(move);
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
		printf("%c%d%c%d%c", from_col + 'a', from_row, to_col + 'a', to_row, promotion_char);
	}
}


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