#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <inttypes.h>
#include <time.h>
#include <ctype.h>

#include "Evaluate.h"
#include "c_array.h"
#include "Position.h"
#include "FindBestMove.h"
#include "Perft.h"
#include "Magic.h"
#include "Zoborist.h"
#include "Transposition.h"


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


char file_char(U16 sqr) {
    char res = (sqr % 8) + 'a';
    return res;
}


void ReadMoves(Position *position, char* data) {
    char* it = data;

    int moves = 0;
    while (*it != '0' && *it != '\0') {
        U16 from_col = it[0] - 'a';
        U16 from_row = -(it[1] - '8');
        U16 from = from_row * 8 + from_col;
        U16 to_col = it[2] - 'a';
        U16 to_row = -(it[3] - '8');
        U16 to = to_row * 8 + to_col;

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
            if (((position->st->castling_rights & WHITE_CASTLE_KINGSIDE) && from == e1 && to == g1) ||
                ((position->st->castling_rights & WHITE_CASTLE_QUEENSIDE) && from == e1 && to == c1) ||
                ((position->st->castling_rights & BLACK_CASTLE_KINGSIDE) && from == e8 && to == g8) ||
                ((position->st->castling_rights & BLACK_CASTLE_QUEENSIDE) && from == e8 && to == c8)) {
                move |= CASTLING;
            }
            if (position->st->en_passant_square && PositionGetPiece(position, from) == PAWN && to == position->st->en_passant_square) {
                move |= EN_PASSANT;
            }
        }

        PositionMakeMove(position, move);
        moves++;
        if (it[4] == '\0') {
            break;
        }
        it += 5;
    }
    //DebugOutputBB(position.blockers_for_king[WHITE]);
    //DebugOutputBB(position.blockers_for_king[BLACK]);
}

inline char debug_lsb(U64 bb) {
    char pos = 0;
    while (!(bb & 1)) {
        pos++;
        bb >>= 1;
    }
    return pos;
}

void hash_test_move_sequence(Position *position, Moves moves) {
    U64 start_hash = position->st->hash;
    DebugOutputPosition(position);
    for (int ind=0; ind<moves.count; ind++) {
        PositionMakeMove(position, moves.moves[ind]);
        DebugOutputPosition(position);
    }
    printf("Unmake start\n");
    for (int ind=0; ind<moves.count; ind++) {
        PositionUnmakeMove(position);
        DebugOutputPosition(position);
    }
    DebugOutputPosition(position);
    if (position->st->hash != start_hash) {
        printf("Grave error!\n");
    }
}


void debug(Position *position) {
    Moves moves;
    moves.count=0;
    AddMove(&moves, CreateMove(e2, e4));
    AddMove(&moves, CreateMove(e7, e5));
    AddMove(&moves, CreateMove(g8, f6));
    hash_test_move_sequence(position, moves);
    // Moves normal;
    // Moves captures;
    // normal = PositionGenerateMoves(position, position->turn, MOVE_TYPE_NORMAL);
    // captures = PositionGenerateMoves(position, position->turn, MOVE_TYPE_CAPTURE);
    // int normal_count=0;
    // for (int ind=0; ind<normal.count; ind++) {
    //  U16 move = normal.moves[ind];
    //  if (PositionGetPiece(position, to_sqr(move)) != ANY || get_special_type(move) == EN_PASSANT) {
    //      normal_count++;
    //  }
    // }
    // DebugOutputPosition(position);
    // printf("Normal Generator: %d\n", normal_count);
    // printf("Captures Generator: %d\n", captures.count);
}


inline void go(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime) {
    //if (moves <= 7) {
    //  depth -= 1;
    //}
    //DebugOutputPosition(GetSearchPosition());
    //MoveEntry head = NegaMax(&position, depth, position.turn == WHITE ? 1 : 0, -INF, INF, 2);
    IterativeDeepSearch(white_time_ms, black_time_ms, white_increment_ms, black_increment_ms, fixed_movetime);
}

void static_evaluate(Position *position) {
    int eval = FlatEvaluate(position);
    printf("Eval is: %d\n", position->turn == WHITE ? eval : -eval);
}

int main() {
    
    char input[2048];

    // fix lol
    MagicInit();
    ZHashInit();
    PositionSystemInit();
    TranspositionTableInit();
    EvalSystemInit();
    SearchSystemInit();

    Position debug_position;

    PositionLoadFen(GetSearchPosition(), startpos_fen);
    PositionLoadFen(&debug_position, startpos_fen);
    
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
                PositionLoadFen(GetSearchPosition(), startpos_fen);
            } else if (strncmp(it, "fen", 3) == 0) {
                it += 4;
                PositionLoadFen(GetSearchPosition(), it);
                while (*it != 'm' && *it != '\n' && *it != '\0') {
                    it++;
                } 
            } else {
                continue;
            } if (strncmp(it, "moves", 5) == 0) {
                it += 6;
                ReadMoves(GetSearchPosition(), it);
            }
            //go(&position);
            DebugOutputPosition(GetSearchPosition());
            fflush(stdout);
        } else if (strncmp(it, "mscore", 6)==0) {
            DebugOutputMoveScores();
        } else if (strncmp(it, "go", 2) == 0) {
            // if (*(it+2) != ' ') {
            //  // default search
            //  go(60000, 60000);
            //  fflush(stdout);
            //  continue;
            // }
            int fixed_movetime=0;
            U32 white_time_ms = 0;
            U32 black_time_ms = 0;
            U32 white_increment_ms = 0;
            U32 black_increment_ms = 0;
            it += 3;
            if (strncmp(it, "movetime", 8)==0) {
                it += 9;
                while (*it != ' ' && *it != '\n' && *it != '\0') {
                    fixed_movetime *= 10;
                    fixed_movetime += (*it) - '0';
                    it++;
                }
                goto begin_search;
            }
            // get white time
            it += 6;
            while (*it != ' ') {
                white_time_ms *= 10;
                white_time_ms += (*it) - '0';
                it++;
            }
            it += 7;
            while (*it != ' ' && *it != '\n' && *it != '\0') {
                black_time_ms *= 10;
                black_time_ms += (*it) - '0';
                it++;
            }
            // inc
            if (*it == ' ') {
                it += 6;
                while (*it != ' ' && *it != '\n' && *it != '\0') {
                    white_increment_ms *= 10;
                    white_increment_ms += (*it) - '0';
                    it++;
                }
            }
            if (*it == ' ') {
                it += 6;
                while (*it != ' ' && *it != '\n' && *it != '\0') {
                    black_increment_ms *= 10;
                    black_increment_ms += (*it) - '0';
                    it++;
                }
            }
        begin_search:
            go(white_time_ms, black_time_ms, white_increment_ms, black_increment_ms,fixed_movetime);
            fflush(stdout);
        } else if (strncmp(it, "staticeval", 10) == 0) {
            it += 11;
            U16 from_col = it[0] - 'a';
            U16 from_row = -(it[1] - '8');
            U16 from = from_row * 8 + from_col;
            U16 to_col = it[2] - 'a';
            U16 to_row = -(it[3] - '8');
            U16 to = to_row * 8 + to_col;
            
            U16 move = CreateMove(from, to);
            int see = StaticExchangeEvaluation(GetSearchPosition(), move, GetSearchPosition()->turn);
            printf("Static exchange evaluation: %d\n", see);
        } else if (strncmp(it, "evaltest", 8) == 0) {
            it += 9;
            char filename[] = "eval_position_dataset.txt";
            FILE *fp = fopen(filename,"r");
            if (fp == NULL) {
                printf("Error: could not open file %s", filename);
            }
            
            char buffer[256];
            while (fgets(buffer,256,fp)) {
                PositionLoadFen(&debug_position,buffer);
                // IterativeDeepSearch(1000,1000,0,0);
                fgets(buffer,256,fp);
                int stockfish_eval = atoi(buffer);
                printf("Stockfish eval: %d\n", stockfish_eval);
            }
            fclose(fp);
        } else if (strncmp(it, "debug", 5) == 0) {
            it += 6;
            if (strncmp(it, "startpos", 8) == 0) {
                it += 9;
                PositionLoadFen(&debug_position, startpos_fen);
            } else if (strncmp(it, "fen", 3) == 0) {
                it += 4;
                PositionLoadFen(&debug_position, it);
                while (*it != 'm' && *it != '\n' && *it != '\0') {
                    it++;
                } 
            }
            if (strncmp(it, "moves", 5) == 0) {
                it += 6;
                ReadMoves(&debug_position, it);
            }
            int is_repitition = IsRepitition(GetSearchPosition(),0);
            printf("Is position repitition: %d\n", is_repitition);
            fflush(stdout);
        } else if (strncmp(it, "eval", word.len) == 0) {
            it += 5;
            if (strncmp(it, "startpos", 8) == 0) {
                it += 9;
                PositionLoadFen(&debug_position, startpos_fen);
            } else if (strncmp(it, "fen", 3) == 0) {
                it += 4;
                PositionLoadFen(&debug_position, it);
                while (*it != 'm' && *it != '\n' && *it != '\0') {
                    it++;
                } 
            } else {
                debug_position = *GetSearchPosition();
            }
            if (strncmp(it, "moves", 5) == 0) {
                it += 6;
                ReadMoves(&debug_position, it);
            }
            static_evaluate(&debug_position);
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
            int fen_num = 0;
            if (it[ind] == ' ' && isdigit(it[ind+1])) {
                fen_num = it[ind+1] - '0';
                it+=2;
            }
            if (fen_num >= 6) {
                printf("There aren't that many perft fen positions!\n");
                continue;
            }

            const char pos2_fen[] = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
            const char pos3_fen[] = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -";
            const char pos4_fen[] = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
            const char pos5_fen[] = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";
            const char pos6_fen[] = "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10";
            const char end_fen[] = "wow\0";
            // idk why but fen 7 just completely bricks it. figure this out lol
            //const char pos7_fen[] = "r3k2r/pbppqpb1/1pn3p1/7p/1N2pPn1/1PP4N/PB1P2PP/2QRKR2 b kq f3 0 1";

            const char *fens[10] = {startpos_fen, pos2_fen, pos3_fen, pos4_fen, pos5_fen, pos6_fen, end_fen};
#ifdef _DEBUG
#endif
            if (fen_num) {
                PositionLoadFen(GetSearchPosition(), fens[fen_num]);
            }
            // PositionMakeMove(&position, CreateMove(e2, e4));
            // PositionMakeMove(&position, CreateMove(a7, a6));
            // PositionMakeMove(&position, CreateMove(f1, b5));
            // PositionMakeMove(&position, CreateMove(b4, b1));
            // PositionMakeMove(&position, CreateMove(f4, f3));
            // PositionMakeMove(&position, CreateMove(a5, b4));
            // PositionMakeMove(&position, CreateMove(c4,c5));
            // PositionMakeMove(&position, CreateMove(b2,b1) | PROMOTION | PROMOTE_QUEEN);
            // PositionMakeMove(&position, CreateMove(d1,c2));
            // PositionMakeMove(&position, CreateMove(a3,e3));
            
            int divide = 1;
            if (divide) {
                U64 total = 0ULL;
                // PositionMakeMove(&position, CreateMove(e2,e4));
                Moves moves = PositionGenerateMoves(GetSearchPosition(), GetSearchPosition()->turn, MOVE_TYPE_NORMAL);
                //PositionRemoveIllegalMoves(&position, &moves);
                for (int i = 0; i < moves.count; i++) {
                    U16 move = moves.moves[i];
                    PositionMakeMove(GetSearchPosition(), move);

                    U64 cnt = Perft(GetSearchPosition(), depth - 1, 0, MOVE_TYPE_CAPTURE);
                    PositionUnmakeMove(GetSearchPosition());
                    total += cnt;
                    printf("%c%d%c%d: %lld\n", file_char(from_sqr(move)), -(from_sqr(move)/8)+8, file_char(to_sqr(move)), -(to_sqr(move) / 8) + 8, cnt);
                }
                printf("\nNodes searched: %lld\n", total);
            } else {
                Perft(GetSearchPosition(), depth, 1, MOVE_TYPE_CAPTURE);
            }
        }
    }
    TranspositionTableTerminate();
    return 0;
}



static void processUCI(void) {
    printf("id name Joshua \"The\" Robot Chess Robot \"Planet \" \"The\" Joshua\r\n");
    printf("id author Joshua\r\n");
    printf("uciok\r\n");
    fflush(stdout);
}

static void processIsReady(void) {
    printf("readyok\r\n");
    printf("info string I loaded\r\n");
    fflush(stdout);
}
