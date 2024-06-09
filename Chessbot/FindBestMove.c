#include "FindBestMove.h"
#include "Position.h"
#include "Evaluate.h"
#include "Transposition.h"
#include "Bitboard.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <assert.h>

#define FINISHED_EVALUATING_DEPTH 254
#define NULL_PRUNE_DEPTH 4

#define LMR_REDUCTION_LIMIT 5
#define LMR_FULL_DEPTH_MOVES 4

const int MAX_CHECK_EXTENSIONS = 4;

int total_searched = 0;
static int transpositions=0;

static int stopped=0;
static int timer_enabled=0;
static clock_t start;
#ifdef debug
static double time_max = 7.0;
#else
static double time_max = 4.0;
#endif
static int search_depth=0;


static inline int me_compare_maximize(const void* a, const void* b) {
    int l = ((SearchNode*)a)->eval;
    int r = ((SearchNode*)b)->eval;
    return (r - l);
}

static inline int me_compare_minimize(const void* a, const void* b) {
    const SearchNode* va = (SearchNode*)a;
    const SearchNode* vb = (SearchNode*)b;
    return va->eval - vb->eval;
}


typedef struct {
    int score;
    U16 move;
} move_order_node;



static Position pos;
Position *GetSearchPosition() {
    return &pos;
}

static inline int score_move(U16 move, U16 prev_best);
static inline void quicksort(move_order_node* scores, Moves *moves, int first, int last);
static inline int Search(int alpha, int beta, int depth);
static void OrderMoves(Moves* moves, U16 prev_best);
static int ply;
static int start_ply;

static int MVV_LVA[7][7];

static U16 killer_moves[256][3];
// history moves are moves that could potentially be good in many positions
// for example there could be many positions where Ng5 is a great move, so
// when we first calculate it as good and it surpasses alpha, we store it in
// here.
static int history_moves[2][7][64];

// length of each line
// static U16 pv_array[256];
// static int pv_length[256];
// static U16 pv_table[256][256];


void PrintMoveStack(Position *p) {
    PositionState *it = p->st;
    int plycp=ply;
    while (plycp--) {
        it--;
    }
    for (plycp=0; plycp < ply; plycp++) {
        output_move_str(it->last_move);
        printf(" ");
        it++;
    }
    printf("\n");
}


void SearchSystemInit() {
    for (PieceType victim=PAWN; victim<=QUEEN; victim++) {
        for (PieceType aggressor=PAWN; aggressor<=KING; aggressor++) {
            int diff = get_piece_value(victim) - get_piece_value(aggressor);
            MVV_LVA[victim][aggressor] = diff;
        }
    }
    //memset(pv_array,0,256*sizeof(U16));
    // memset(pv_table, 0, 256 * 256 * sizeof(U16));
    // memset(pv_length, 0, 256 * sizeof(int));
    memset(history_moves, 0, 2*7*64 * sizeof(int));
    memset(killer_moves, 0, 256*3 * sizeof(U16));
    // Position pos;
    // PositionLoadFen(&pos, startpos_fen);
    // PositionMakeMove(&pos, CreateMove(e2, e4));
    // PositionMakeMove(&pos, CreateMove(b8, c6));
    // PositionMakeMove(&pos, CreateMove(d1, h5));
    // PositionMakeMove(&pos, CreateMove(g8, f6));
    // PositionMakeMove(&pos, CreateMove(b2, b4));
    // Moves moves = PositionGenerateMoves(&pos, pos.turn);
    // OrderMoves(&moves, &pos);
    // DebugOutputPosition(&pos);
}



static int gs;
int giganum=0;
void IterativeDeepSearch(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime) {
    int eval=INF;
    int depth;
    stopped = 0;
    // it takes like 2 seconds to do depth 6, but only like 10 seconds to do depth 8... WTF?!?!
    //return NegaMax(position, target_depth, maximizing_player, -INF, INF, 2, 0);
    //Moves moves = PositionGenerateMoves(position, maximizing_player ? WHITE : BLACK);
    total_searched = 0;
    transpositions=0;
    ply=0;
    start_ply = pos.ply;
    gs = GetGamestate(&pos);
    // search length
    timer_enabled = 1;

    depth=1;

    // reset data structures at the end, so we don't need to wait on the memset for each actual move
    memset(killer_moves, 0, 256 * 3 * sizeof(U16));
    memset(history_moves, 0, 2 * 7 * 64 * sizeof(int));
    // memset(pv_array, 0, 256 * sizeof(U16));
    // memset(pv_table, 0, 256 * 256 * sizeof(U16));
    // memset(pv_length, 0, 256 * sizeof(int));

    TT_Entry *tte = TT_GetEntry(pos.st->hash);
    double time_left, time_left_after_move;
    double increment=0;
    if (fixed_movetime) {
        time_left = fixed_movetime/1000.0;
        time_max = fixed_movetime/1000.0;
    } else {
        time_left = (pos.turn == WHITE ? white_time_ms : black_time_ms) / 1000.0;
        increment = (pos.turn == WHITE ? (white_increment_ms/1000.0) : (black_increment_ms/1000.0));
        time_left_after_move = time_left + increment;
        if (gs == MIDDLEGAME) {
            time_max = time_left * 0.062 + increment * 0.5;
        } else {
            time_max = time_left * 0.05 + increment * 0.5;
        }

        time_max = MIN(time_left,time_max);
    }


    int target_depth = 60;
    int alpha = -INF;
    int beta = INF;
    start = clock();
    evaluated_positions = 0;
    int missed_windows=0;

    int eval_at_beginning_of_iter=EVAL_NONE;
    TT_ClearDebugInfo();
    double extension=0;
    //U16 prev_move;
    int print_eval = INF;
    for (; depth <= target_depth; depth++) {
        if (stopped) {
            break;
        }
        // sort best moves
        clock_t start_this_iter = clock();
        search_depth = depth;
        alpha = -INF;
        beta = INF;
        // prev_move = best_move;
        eval_at_beginning_of_iter = eval;
        U64 hash = pos.st->hash;
        eval = Search(alpha, beta, depth);
        if (!stopped) {
            print_eval = eval;
        }


        // if (eval < alpha || eval > beta) {
        //  alpha = -INF;
        //  beta = INF;
        //  depth--;
        //  missed_windows++;
        //  continue;
        // }
        // if (missed_windows < 2) {
        //  alpha = eval - 25;
        //  beta = eval + 25;
        // } else {
        //  alpha = -INF;
        //  beta = INF;
        // }

        printf("info depth %d ",depth);
        if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
            int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
            printf("score mate %d ",mate_in);
        } else {
            printf("score cp %d ",print_eval);
        }
        printf("nodes %d", total_searched);
        // trace pv
        // TT_Entry *tte = TT_GetEntry(pos.st->hash);
        // int len=0;
        // U64 hashes[128];
        // const U64 start_hash = pos.st->hash;
        // while (tte && TT_IsPvNode(tte)) {
        //  assert(tte->key == pos.st->hash);
        //  output_move_str(tte->move);
        //  PositionMakeMove(&pos, tte->move);
        //  hashes[len] = pos.st->hash;
        //  tte = TT_GetEntry(pos.st->hash);
        //  len++;
        //  ply++;
        //  printf(" ");
        // }
        // while (len--) {
        //  assert(hashes[len] == pos.st->hash);
        //  PositionUnmakeMove(&pos);
        //  ply--;
        // }
        // assert(start_hash == pos.st->hash);
        TT_Entry *n_entry = TT_GetEntry(pos.st->hash);
        assert(hash == pos.st->hash);
        assert(n_entry != NULL);
        assert(n_entry->key == (pos.st->hash>>32));
        //if (tte) {
            //assert(n_entry - tte < 5);
        //}
        tte = n_entry;

        Position iter_pos = pos;
        int o_ply=ply;
        if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
            int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
            target_depth = mate_in;
            continue;
            /*
            printf("Found mate in %d\n", mate_in);
            for (int i=0; i<mate_in; i++) {
                if (tte == NULL) {
                    printf(" Can't find mate!!!!\n");
                    break;
                }
                if (tte->move == MOVE_NONE || tte->move == MOVE_NULL) {
                    printf(" Can't finish mate afte rmove %d!!!", i);
                    break;
                }
                output_move_str(tte->move);
                PositionMakeMove(&iter_pos,tte->move);
                ply++;
                tte = TT_GetEntry(iter_pos.st->hash);
                printf(" ");
            }
            printf("\n");
            ply = o_ply;

            break;
            */
        }

        printf (" pv");
        for (int i=0; i<depth; i++) {
            if (tte == NULL) {
                printf("principle variation ran out!\n");
                break;
            }
            if (tte->move == MOVE_NONE || tte->move == MOVE_NULL) {
                break;
            }
            printf(" ");
            output_move_str(tte->move);
            PositionMakeMove(&iter_pos,tte->move);
            ply++;
            tte = TT_GetEntry(iter_pos.st->hash);
        }
        ply = o_ply;

        printf("\n");
        //printf("GIGANUM %d\n",giganum);
        fflush(stdout);

        if (timer_enabled) {
            clock_t end = clock();
            double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
            double time_this_iter = ((double) (end - start_this_iter)) / CLOCKS_PER_SEC;
            if (fixed_movetime == 0) {
                if (depth >= 4 && abs(eval_at_beginning_of_iter - eval) > 150) {
                    // check if you can alot a little extra time
                    if ((time_left - time_used_total) > time_left * 0.03) {
                        extension = time_left * 0.03;
                        time_max += extension;
                        if (increment != 0 && time_left - time_max > increment/2.0) {
                            extension += MIN(time_left - time_max,increment);
                            time_max += extension;
                        }
                    }
                }
            }
            if ((time_max - time_used_total) <= time_this_iter) {
                stopped = 1;
                break;
            }
        }
    }
    
    tte = TT_GetEntry(pos.st->hash);
    assert(TT_GetNodeType(tte) == BOUND_EXACT);
    printf("\n");
    BestMoveOutput(tte->move);
    if (extension) {
        printf("Extended search by %f seconds\n", extension);
    }

    clock_t end = clock();
    double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
    printf("Searched %d nodes in %f seconds\n", total_searched, time_used_total);
    printf("Evaluated %d positions\n", evaluated_positions);
    //printf("Reached depth %d\n", depth);
    TT_DebugOutput();
    printf("Best move has eval: %d\n", pos.turn == WHITE ? eval : -eval);
    printf("Missed windows: %d\n", missed_windows);
    printf("Transpositions: %d\n", transpositions);
    // } else {
    //BestMoveOutput(tte->move);
    //assert(tte->move == pv_table[0][0]);
    //}
    if (!tte) {
        printf("Something not good has happened!\n");
    }

    // if (tte->move != pv_table[0][0]) {
    //  printf("Mismatch! TT move: ");
    //  output_move_str(tte->move);
    //  printf("    pv move: ");
    //  output_move_str(pv_table[0][0]);
    //  printf("\n");
    // }
}


static inline int score_move(U16 move, U16 prev_best) {
    // if its primary variation put it first
    assert(move != MOVE_NONE);
    
    if (move == prev_best) {
        return 5000000;
    }
    // promotions
    if (get_special_type(move) == PROMOTION) {
        int score = 750000;
        int promo_type = get_promotion_type(move);
        // int pt_bonus = promo;
        // if (promo_type == PROMOTE_QUEEN) {
        //     new_pt = QUEEN;
        // } else if (promo_type == PROMOTE_KNIGHT) {
        //     new_pt = KNIGHT;
        // } else if (promo_type == PROMOTE_BISHOP) {
        //     new_pt = BISHOP;
        // } else if (promo_type == PROMOTE_ROOK) {
        //     new_pt = ROOK;
        // }
        // assert(new_pt != ANY);
        // score += get_piece_value(new_pt);
        
        // they're actually naturally sorted by value
        score += PositionGetPiece(&pos, to_sqr(move)) + promo_type;
        return score;
    }

    // would literally be SO FUCKING EASY TO ADD STATIC EXCHANGE EVALUATION HERE!!!

    // capture
    // doesnt include en passant
    if (get_bit(pos.pieceBB[ANY],to_sqr(move))) {
        // int capture_score = StaticExchangeEvaluation(&pos,move,pos.turn);
        int capture_score = MVV_LVA[PositionGetPiece(&pos, to_sqr(move))][PositionGetPiece(&pos, from_sqr(move))];
        if (capture_score >= 0) {
            return capture_score + 50000;
        } else {
            return 25000 + capture_score;
        }
    }
    // killer moves
    if (move == killer_moves[ply][0]) {
        return 30003;
    } else if (move == killer_moves[ply][1]) {
        return 30002;
    } else if (move == killer_moves[ply][2]) {
        return 30001;
    }
    
    return history_moves[pos.turn][PositionGetPiece(&pos, from_sqr(move))][to_sqr(move)];
}



static inline int move_compare_maximize(const void* a, const void* b) {
    const move_order_node *A = a, *B = b;
    return (A->score < B->score) - (A->score > B->score);
}

/*int move_sort_scores[4096];
static inline int move_direct_score_maximize(const void* a, const void* b) {
    const U16 *A = a, *B = b;
    return (move_sort_scores[*A] < move_sort_scores[*B]) - (move_sort_scores[*A] > move_sort_scores[*B]);
}
*/

static inline void quicksort_moves(move_order_node* scores, Moves* moves, int first, int last) {
    int i, j, pivot;
    if(first<last){
        pivot=first;
        i=first;
        j=last;
        
        while(i<j){
            while(scores[i].score>=scores[pivot].score&&i<last)
                i++;
            while(scores[j].score<scores[pivot].score)
                j--;
            if(i<j){
                move_order_node temp=scores[i];
                scores[i]=scores[j];
                scores[j]=temp;
                moves->moves[i] = scores[i].move;
                moves->moves[j] = scores[j].move;
            }
        }

        move_order_node temp=scores[pivot];
        scores[pivot]=scores[j];
        scores[j]=temp;
        moves->moves[pivot] = scores[j].move;
        moves->moves[j] = scores[j].move;

        quicksort_moves(scores,moves,first,j-1);
        quicksort_moves(scores,moves,j+1,last);
    }
}


// select sort


static move_order_node move_scores[218];
// we need this to NOT use qsort!!! This like, absolutely needs to be done inplace!!!
static inline void OrderMoves(Moves* moves, U16 prev_best) {
    for (int ind=0; ind<moves->count; ind++) {
        move_scores[ind].move = moves->moves[ind];
        move_scores[ind].score = score_move(moves->moves[ind], prev_best);
    }

    qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
    for (int ind=0; ind<moves->count; ind++) {
        moves->moves[ind] = move_scores[ind].move;
    }
}

static void OrderCaptures(Moves* moves, U16 prev_best) {
    for (int ind=0; ind<moves->count; ind++) {
        const U16 move = moves->moves[ind];
        move_scores[ind].move = move;
        if (move == prev_best) {
            move_scores[ind].score = 20000;
        } else {
            //score = StaticExchangeEvaluation(&pos, move, pos.turn);
            move_scores[ind].score = MVV_LVA[PositionGetPiece(&pos, to_sqr(move))][PositionGetPiece(&pos, from_sqr(move))];
        }
    }

    qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
    for (int ind=0; ind<moves->count; ind++) {
        moves->moves[ind] = move_scores[ind].move;
    }
}

static inline void check_time() {
    if (timer_enabled == 0) {
        return;
    }
    clock_t end = clock();
    double time_used = ((double) (end - start)) / CLOCKS_PER_SEC;
    if (time_used >= time_max) {
        stopped = 1;
    }
}


// if you find a bound_low / ALL_NODE, and the eval is > alpha, set alpha to that eval
// since it was searched at a greater depth we just narrow the window, without losing
// any accuracy
static inline int read_hash_entry(TT_Entry *previous_results, int *alpha, int *beta) {
    NodeType type = TT_GetNodeType(previous_results);
    if (type == BOUND_UPPER && previous_results->eval >= *beta) {
        return *beta;
    } if (type == BOUND_LOWER) {
        if (previous_results->eval <= *alpha) {
            return *alpha;
        } else {
            *(alpha) = previous_results->eval;
        }
    } if (type == BOUND_EXACT) {
        return previous_results->eval;
    }
    return EVAL_NONE;
}


static inline int Quiescence(int alpha, int beta, int depth) {
    int best_eval;
    int stand_pat=-INF;
    U16 best_move = MOVE_NONE;

    if (IsDeadDraw(&pos) || IsRepitition(&pos,2)) {
        return 0;
    }

    TT_Entry *tte = TT_GetEntry(pos.st->hash);
    if (tte) {
        return tte->eval;
    }
    if (pos.st->is_check) {
        best_eval = -INF;
    } else {
        if (pos.st->static_eval == EVAL_NONE) {
            pos.st->static_eval = FlatEvaluate(&pos);
        }
        best_eval = pos.st->static_eval;

        if (best_eval >= beta) {
            // if (!tte) {
            //  TT_Entry n_entry = CreateTTEntry(pos.st->hash, MOVE_NONE, EVAL_NONE, DEPTH_NONE, best_eval, BOUND_HIGH, 0);
            //  TT_SetEntry(n_entry);
            // } else {
            //  tte->static_eval = pos.st->static_eval;
            // }
            return best_eval;
        } if (best_eval > alpha) {
            alpha = best_eval;
        // } if (best_eval + 950 < alpha && pos.st->captured==0) {
        //     return best_eval;
        }
    }

    // 8 or 10?
    if (depth > 10) {
        return best_eval;
    }
    stand_pat = best_eval;

    Moves moves = PositionGenerateMoves(&pos, pos.turn, MOVE_TYPE_CAPTURE);
    if (pos.st->is_check) {
        if (moves.count == 0) {
            return eval_mated_in(ply);
        }
        OrderMoves(&moves, best_move);
    } else {
        OrderCaptures(&moves, best_move);
    }
    for (int ind=0; ind<moves.count; ind++) {
        U16 move = moves.moves[ind];
        // if negative static eval, don't bother
        // CONSIDER DELETING THIS
        if (pos.st->is_check == 0) {
            if (stand_pat + StaticExchangeEvaluation(&pos, move, pos.turn) < alpha) {
                continue;
            }
        }

        PositionMakeMove(&pos, move);
        ply++;
        int eval = -Quiescence(-beta, -alpha, depth+1);
        PositionUnmakeMove(&pos);
        ply--;
        if (eval > best_eval) {
            best_eval = eval;
            if (eval > alpha) {
                best_move = move;
                alpha = eval;
                if (eval >= beta) {
                    break;
                }
            }
        }
    }
    return best_eval;
}

void DebugOutputMoveScores() {
    Moves moves = PositionGenerateMoves(GetSearchPosition(), GetSearchPosition()->turn, MOVE_TYPE_NORMAL);
    if (moves.count == 0) {
        printf("No legal moves.\n");
    } else {
        U16 best_move = MOVE_NONE;
        TT_Entry *tte = TT_GetEntry(GetSearchPosition()->st->hash);
        if (tte) {
            best_move = tte->move;
        }
        OrderMoves(&moves, best_move);
        for (int ind=0; ind<moves.count; ind++) {
            int best_ind=ind;
            for (int i=ind+1; i<moves.count; i++) {
                if (move_scores[i].score > move_scores[best_ind].score) {
                    best_ind = i;
                }
            }
            move_order_node best_move_node = move_scores[best_ind];
            move_scores[best_ind] = move_scores[ind];
            move_scores[ind] = best_move_node;

            output_move_str(move_scores[ind].move);
            printf(": %d\n",move_scores[ind].score);
        }
    }

}


static inline int Search(int alpha, int beta, int depth) {
    check_time();
    if (stopped) {
        return 0;
    }
    
    assert(alpha < beta);
    total_searched++;


    if (depth <= 0) {
        return Quiescence(alpha, beta, 0);
    }

    if (ply != 0 && IsRepitition(&pos,2)) {
        return 0;
    }

    int new_depth = DEPTH_NONE;
    U16 best_move = MOVE_NONE;
    int best_eval = -INF;
    int storePV=0;
    
    int zwSearch = (beta-alpha <= 1);

    // retrieve hash table entry
    TT_Entry *tte = TT_GetEntry(pos.st->hash);
    int node_type=DONT_EXIST;
    if (tte) {
        assert(tte->key == (pos.st->hash>>32));
        node_type = TT_GetNodeType(tte);
        best_move = tte->move;
        // }
        if (tte->depth >= depth) {
            if (node_type == BOUND_EXACT) {
                transpositions++;
                return tte->eval;
            } else if (node_type == BOUND_LOWER) {
                if (tte->eval >= beta) {
                    return tte->eval;
                } else if (tte->eval > alpha) {
                    alpha = tte->eval;
                }
                best_eval = tte->eval;
            } else if (node_type == BOUND_UPPER) {
                if (tte->eval < beta) {
                    return tte->eval;
                }
            }
            /*
            return tte->eval;
            best_eval = tte->eval;
            if (node_type == BOUND_EXACT) {
                transpositions++;
                return tte->eval;
            } else if (node_type == BOUND_UPPER) {
                if (tte->eval >= beta) {
                    transpositions++;
                    return tte->eval;
                } else if (tte->eval >= alpha) {
                    alpha = tte->eval;
                    best_move = tte->move;
                }
            } else if (node_type == BOUND_LOWER) {
                if (tte->eval >= beta) {
                    transpositions++;
                    return tte->eval;
                } else {
                    if (tte->eval > alpha) {
                        alpha = tte->eval;
                    }
                    best_eval = tte->eval;
                    // if (best_eval >= beta) {
                    //  // add this - if move is capture, then etc.
                    //  if ((pos.st+1)->captured == 0 && killer_moves[ply][0] != best_move) {
                    //      killer_moves[ply][2] = killer_moves[ply][1];
                    //      killer_moves[ply][1] = killer_moves[ply][0];
                    //      killer_moves[ply][0] = best_move;
                    //  }
                    //  transpositions++;
                    //  return beta;
                    // }
                }
            }
            */
        }

    }

    // futility pruning
    // if (zwSearch && depth >= 5 && pos.piece_count_total >= 5 && pos.st->is_check == 0 && pos.st->captured == 0 && ply) {
    //  int futility_eval = best_eval;
    //  if (best_eval == -INF) {
    //      if (pos.st->static_eval == EVAL_NONE) {
    //          pos.st->static_eval = FlatEvaluate(&pos);
    //      }
    //      futility_eval = pos.st->static_eval;
    //  }
    //  if (futility_eval + 1000 < alpha) {
    //      depth--;
    //      if (futility_eval + 1500 < alpha) {
    //          return futility_eval;
    //      }
    //  }
    // }

    // TODO: bot can't detect threefold!!!
    // null pruning
    if (pos.piece_count_total >= 5 && depth >= NULL_PRUNE_DEPTH && pos.st->is_check == 0 && ply && !pos.st->captured) {
        PositionMakeNullMove(&pos);
        ply++;
        int R = 2;
        if (depth >= 6) {
            R = depth/3+1;
        }
        int null_eval = -Search(-beta, -beta+1, depth-R-1);
        PositionUnmakeNullMove(&pos);
        ply--;
        if (stopped) {
            return 0;
        }
        if (null_eval >= beta) {
            return beta;
        }
    }

    // movegen
    Moves moves = PositionGenerateMoves(&pos, pos.turn, MOVE_TYPE_NORMAL);
    if (moves.count == 0) {
        if (pos.st->is_check == 0) {
            return 0;
        } else {
            return eval_mated_in(ply);
        }
    }
    OrderMoves(&moves, best_move);

    int score;

    new_depth = depth-1;

    for (int ind=0; ind<moves.count; ind++) {
        // int best_ind=ind;
        // for (int i=ind+1; i<moves.count; i++) {
        //     if (move_scores[i].score > move_scores[best_ind].score) {
        //         best_ind = i;
        //     }
        // }
        // move_order_node best_move_node = move_scores[best_ind];
        // move_scores[best_ind] = move_scores[ind];
        // move_scores[ind] = best_move_node;
        // U16 move = move_scores[ind].move;

        // output_move_str(move_scores[ind].move);
        // printf(": %d\n",move_scores[ind].score);
        U16 move = moves.moves[ind];

        PieceType move_piece = PositionGetPiece(&pos, from_sqr(move));
        // int static_eval=EVAL_NONE;
        // if (PositionGetPiece(&pos, to_sqr(move))) {
        //  static_eval = StaticExchangeEvaluation(&pos, move, pos.turn);
        // }
        PositionMakeMove(&pos, move);
        ply++;
        const int was_capture = pos.st->captured;
        if (IsDeadDraw(&pos) || IsRepititionWithinSearch(&pos,start_ply)) {
            score=0;
        } else {
            // best move not found yet
            if (ind < (gs == ENDGAME ? 6 : 3)) {
                score = -Search(-beta,-alpha,new_depth);
            } else {
                if (depth >= LMR_REDUCTION_LIMIT && ind >= LMR_FULL_DEPTH_MOVES && pos.st->is_check == 0) {
                    int r = 1;
                    if (!was_capture && history_moves[!pos.turn][move_piece][to_sqr(move)] > 400) {
                        r++;
                    // } if (best_eval < beta - 400) {
                    //  r++;
                    }
                    r += zwSearch;
                    // fw this?
                    // if (node_type == BOUND_LOWER) {
                    //  r++;
                    // }

                    score = -Search(-alpha-1,-alpha,new_depth-r);
                } else {
                    score = -Search(-alpha-1,-alpha,new_depth-1);
                } if (score > alpha) {
                    score = -Search(-beta,-alpha,new_depth);
                }
            }
        }
        // do a full search on:
        // 1. the first move in pv node
        // 2. pv nodes that fail high on the zero window
        PositionUnmakeMove(&pos);
        ply--;

        if (stopped) {
            return 0;
        }

        if (score > best_eval) {
            best_eval = score;
            best_move = move;

            if (best_eval > alpha) {
                storePV= 1;
                if (was_capture == 0) {
                    history_moves[pos.turn][move_piece][to_sqr(move)] += depth*depth;
                }
                alpha = best_eval;

                if (best_eval >= beta) {
                    storePV = 0;
                    if ((pos.st+1)->captured == 0) {
                        killer_moves[ply][2] = killer_moves[ply][1];
                        killer_moves[ply][1] = killer_moves[ply][0];
                        killer_moves[ply][0] = move;
                    }
                    break;
                }
                // pv_table[ply] = best_move;
                // // copy table upwards
                // if (pv_length[ply + 1] > 0) {
                //  memcpy(&pv_table[ply][ply + 1], &pv_table[ply + 1][ply + 1], (pv_length[ply + 1] - (ply + 1)) * sizeof(U16));
                //  pv_length[ply] = pv_length[ply + 1];
                // }
            }
        }
    }

    if (stopped) {
        return 0;
    }

    if (storePV || best_eval >= beta) {
    // if (storePV || best_eval < alpha) {
        //assert(best_move != MOVE_NONE);
        //assert(IsMoveLegal(&pos, best_move));
        TT_Entry new_entry;
        NodeType type = storePV ? BOUND_EXACT : best_eval >= beta ? BOUND_LOWER : BOUND_UPPER;
        // if (storePV) {
        // }
        new_entry = CreateTTEntry(pos.st->hash, best_move, best_eval, (U8)depth, pos.st->static_eval, type, search_depth);
        // if (tte) {
        //  *tte = new_entry;
        // } else {
        //giganum++;
        TT_SetEntry(new_entry,pos.st->hash);
        // }
    // } else if (best_eval >= beta || best_eval < alpha) {
    //  NodeType nt= DONT_EXIST;
    //  if (best_eval >= beta) {
    //      // move is AT LEAST this good
    //      nt = BOUND_UPPER;
    //  } else {
    //      // move is AT LEAST this bad
    //      nt = BOUND_LOWER;
    //      best_move = MOVE_NONE;
    //      // return best_eval;
    //  }

    //  TT_Entry new_entry = CreateTTEntry(pos.st->hash, best_move, best_eval, (U8)depth, pos.st->static_eval, nt, search_depth);
    //  TT_SetEntry(new_entry);
    }
    return best_eval;
}
