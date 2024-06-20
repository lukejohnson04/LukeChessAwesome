#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <inttypes.h>
#include <time.h>
#include <ctype.h>

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#endif

#include "Evaluate.h"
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
        const U16 from_col = it[0] - 'a';
        const U16 from_row = -(it[1] - '8');
        const U16 to_row = -(it[3] - '8');
        const U16 to_col = it[2] - 'a';
        
        U16 from = from_row * 8 + from_col;
        U16 to = to_row * 8 + to_col;

        U16 move = CreateMove(from, to);
        if (it[4] > 'a' && it[4] < 'z') {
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
        } else if (position->st->en_passant_square && PositionGetPiece(position, from) == PAWN && to == position->st->en_passant_square) {
            move |= EN_PASSANT;
        } else if ((from == e1 && to == g1 && (position->st->castling_rights & WHITE_CASTLE_KINGSIDE)) ||
            (from == e1 && to == c1 && (position->st->castling_rights & WHITE_CASTLE_QUEENSIDE)) ||
            (from == e8 && to == g8 && (position->st->castling_rights & BLACK_CASTLE_KINGSIDE)) ||
            (from == e8 && to == c8 && (position->st->castling_rights & BLACK_CASTLE_QUEENSIDE))) {
            move |= CASTLING;
        }

        PositionMakeMove(position, move);
        moves++;
        if (it[4] == '\0') {
            break;
        }
        it += 5;
    }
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
        #ifdef DEBUG
            DebugOutputPosition(GetSearchPosition());
        #endif
            fflush(stdout);
        } else if (strncmp(it, "mscore", 6)==0) {
            DebugOutputMoveScores();
        } else if (strncmp(it, "qsearch", 7) == 0) {
            DebugQueiscence();
        } else if (strncmp(it, "go", 2) == 0) {
            int fixed_movetime=0;
            U32 white_time_ms = 0;
            U32 black_time_ms = 0;
            U32 white_increment_ms = 0;
            U32 black_increment_ms = 0;
            int search_depth = 0;
            it += 2;
            if (*it == '\n') {
                goto begin_search;
            }
            it++;
            if (strncmp(it, "movetime", 8)==0) {
                it += 9;
                while (*it != ' ' && *it != '\n' && *it != '\0') {
                    fixed_movetime *= 10;
                    fixed_movetime += (*it) - '0';
                    it++;
                }
                goto begin_search;
            } if (strncmp(it,"depth",5)==0) {
                it += 6;
                while (*it != ' ' && *it != '\n' && *it != '\0') {
                    search_depth *= 10;
                    search_depth += (*it) - '0';
                    it++;
                }
                fixed_movetime = INF;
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
            start_search_threads(white_time_ms, black_time_ms, white_increment_ms, black_increment_ms, fixed_movetime, search_depth);
            fflush(stdout);
        } else if (strncmp(it, "stop", 4) == 0) {
            stop_search_threads();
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
            PositionMakeMove(GetSearchPosition(),CreateMove(g1,f3));
            PositionMakeMove(GetSearchPosition(),CreateMove(g8,f6));
            PositionMakeMove(GetSearchPosition(),CreateMove(f3,g1));
            PositionMakeMove(GetSearchPosition(),CreateMove(f6,g8));
            PositionMakeMove(GetSearchPosition(),CreateMove(g1,f3));
            // PositionMakeMove(GetSearchPosition(),CreateMove(g7,g6));
            int rep = IsRepititionWithinSearch(GetSearchPosition(),1);
            printf("Is repitition: %d\n",rep);
            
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
        } else if (strncmp(it,"ucinewgame",10)==0) {
            TranspositionTableInit();
            //printf("Reset transposition table");
        } else if (strncmp(it, "ttperft", word.len) == 0) {
            int depth = 0;
            it +=8;
            int ind = 0;
            while (it[ind] != '\n' && it[ind] != '\0' && it[ind] != ' ') {
                depth *= 10;
                depth += it[ind] - '0';
                ind++;
            }
            Perft(GetSearchPosition(), depth, 0, MOVE_TYPE_NORMAL,1);
            U64 total = Perft(GetSearchPosition(), depth, 0, MOVE_TYPE_NORMAL,2);
            printf("Total:					%lld\n\n", total);
            TT_DebugOutput();
        } else if (strncmp(it, "perft", word.len) == 0) {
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
            int divide = 1;
            if (divide) {
                U64 total = 0ULL;
                // PositionMakeMove(&position, CreateMove(e2,e4));
                Moves moves = PositionGenerateMoves(GetSearchPosition(), GetSearchPosition()->turn, MOVE_TYPE_NORMAL);
                //PositionRemoveIllegalMoves(&position, &moves);
                for (int i = 0; i < moves.count; i++) {
                    U16 move = moves.moves[i];
                    PositionMakeMove(GetSearchPosition(), move);

                    U64 cnt = Perft(GetSearchPosition(), depth - 1, 0, MOVE_TYPE_CAPTURE,0);
                    PositionUnmakeMove(GetSearchPosition());
                    total += cnt;
                    printf("%c%d%c%d: %lld\n", file_char(from_sqr(move)), -(from_sqr(move)/8)+8, file_char(to_sqr(move)), -(to_sqr(move) / 8) + 8, cnt);
                }
                printf("\nNodes searched: %lld\n", total);
            } else {
                Perft(GetSearchPosition(), depth, 1, MOVE_TYPE_CAPTURE,0);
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
