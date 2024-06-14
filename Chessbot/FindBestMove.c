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
#include <windows.h>

#define FINISHED_EVALUATING_DEPTH 254
#define NULL_PRUNE_DEPTH 4

#define LMR_REDUCTION_LIMIT 3
#define LMR_FULL_DEPTH_MOVES 4

const int MAX_CHECK_EXTENSIONS = 4;

int total_searched = 0;
static int transpositions=0;

int stopped=0;
static int timer_enabled=0;
clock_t start;

GlobalSearchState search_state;


typedef struct {
    int score;
    U16 move;
} move_order_node;


typedef struct SearchProps {
    Position *pos;
    int main_thread;
    int ply;
    int start_ply;
    U16 killer_moves[256][3];
    int history_moves[2][7][64];
} SearchProps;


Position *GetSearchPosition() {
    static Position global_position;
    return &global_position;
}

static inline int score_move(SearchProps *search, U16 move, U16 prev_best);
static inline void quicksort(move_order_node* scores, Moves *moves, int first, int last);
static inline int Search(SearchProps *search, int alpha, int beta, int depth, int null_search);
static void OrderMoves(Moves* moves, U16 prev_best);

static int MVV_LVA[7][7];

// history moves are moves that could potentially be good in many positions
// for example there could be many positions where Ng5 is a great move, so
// when we first calculate it as good and it surpasses alpha, we store it in
// here.

// length of each line
// static U16 pv_array[256];
// static int pv_length[256];
// static U16 pv_table[256][256];


// void PrintMoveStack(Position *p) {
//     PositionState *it = p->st;
//     int plycp=ply;
//     while (plycp--) {
//         it--;
//     }
//     for (plycp=0; plycp < ply; plycp++) {
//         output_move_str(it->last_move);
//         printf(" ");
//         it++;
//     }
//     printf("\n");
// }


void SearchSystemInit() {
    for (PieceType victim=PAWN; victim<=QUEEN; victim++) {
        for (PieceType aggressor=PAWN; aggressor<=KING; aggressor++) {
            int diff = get_piece_value(victim) - get_piece_value(aggressor);
            MVV_LVA[victim][aggressor] = diff;
        }
    }
    // memset(history_moves, 0, 2*7*64 * sizeof(int));
    // memset(killer_moves, 0, 256*3 * sizeof(U16));
}


static HANDLE search_threads[NUM_THREADS];

inline void stop_search_threads() {
    stopped=1;

    clock_t end = clock();
    double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
    TT_Entry *tte = TT_GetEntry(GetSearchPosition()->st->hash);
    printf("\nFound move in %f seconds\n\r",time_used_total);
    assert(tte!=NULL);
    BestMoveOutput(tte->move);
    // printf("%d pawn transpositions out of %d retrievals\n",pawn_transpositions,pawn_retrievals);
    fflush(stdout);
}

DWORD WINAPI search_thread_start(void *args) {
    int thread_num = *(int*)args;
    free(args);

    IterativeDeepSearch(thread_num==0 ? 1 : 0);

    return 0;
}


void start_search_threads(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime, int search_depth) {
    search_state.white_time_ms = white_time_ms;
    search_state.black_time_ms = black_time_ms;
    search_state.white_increment_ms = white_increment_ms;
    search_state.black_increment_ms = black_increment_ms;
    search_state.fixed_movetime = fixed_movetime;
    search_state.search_depth = search_depth;
    search_state.time_max = 3.0;
    start = clock();

    stopped = 0;    
    total_searched = 0;
    transpositions=0;

    TT_ClearDebugInfo();

    DWORD threadId;
    for (int num=0; num<NUM_THREADS; num++) {
        int *thread_num_heap = malloc(sizeof(int));
        if (thread_num_heap == NULL ) {
            printf("OH FUCK!\n");
            return;
        }
        *thread_num_heap = num;
        search_threads[num] = CreateThread(NULL, 0, &search_thread_start, thread_num_heap, 0, &threadId);
    }
}


void IterativeDeepSearch(int main_thread) {
    int eval=INF;
    int depth;

    Position pos = *GetSearchPosition();

    int gs = GetGamestate(&pos);
    // search length
    timer_enabled = 1;
    depth=1;

    TT_Entry *tte = TT_GetEntry(pos.st->hash);
    double time_left, time_left_after_move;
    double increment=0;
    if (main_thread) {
        if (search_state.fixed_movetime) {
            time_left = search_state.fixed_movetime/1000.0;
            search_state.time_max = search_state.fixed_movetime/1000.0;
        } else {
            time_left = (pos.turn == WHITE ? search_state.white_time_ms : search_state.black_time_ms) / 1000.0;
            if (time_left == 0) {
                // infinite time
                timer_enabled = 0;
            } else {
                increment = (pos.turn == WHITE ? (search_state.white_increment_ms/1000.0) : (search_state.black_increment_ms/1000.0));
                time_left_after_move = time_left + increment;
                if (gs == MIDDLEGAME) {
                    search_state.time_max = time_left * 0.062 + increment * 0.5;
                } else {
                    search_state.time_max = time_left * 0.05 + increment * 0.5;
                }

                search_state.time_max = MIN(time_left,search_state.time_max);
            }
        }
    } else {
        search_state.time_max = 0;
        timer_enabled = 0;
        time_left = 0;
    }

    int target_depth = search_state.search_depth == 0 ? 60 : search_state.search_depth;
    int alpha = -INF;
    int beta = INF;
    evaluated_positions = 0;
    int missed_windows=0;

    int eval_at_beginning_of_iter=EVAL_NONE;
    double extension=0;
    if (main_thread) {
        printf("Allocating %f seconds\n", search_state.time_max);
    }
    //U16 prev_move;
    int print_eval = INF;
    SearchProps search;
    search.pos = &pos;
    search.main_thread = main_thread;
    search.ply = 0;
    search.start_ply = pos.ply;
    memset(search.history_moves, 0, 2*7*64 * sizeof(int));
    memset(search.killer_moves, 0, 256*3 * sizeof(U16));

    for (; depth <= target_depth; depth++) {
        if (stopped) {
            ExitThread(0);
            break;
        }
        // sort best moves
        clock_t start_this_iter = clock();
        alpha = -INF;
        beta = INF;
        eval_at_beginning_of_iter = eval;
        U64 hash = pos.st->hash;
        eval = Search(&search, alpha, beta, depth, 0);
        if (!stopped) {
            print_eval = eval;
        }

        if (main_thread) {
            printf("info depth %d ",depth);
            if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
                int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
                printf("score mate %d ",mate_in);
            } else {
                printf("score cp %d ",print_eval);
            }
            printf("nodes %d", total_searched);
            fflush(stdout);
        }

        TT_Entry *n_entry = TT_GetEntry(pos.st->hash);
        assert(n_entry != NULL);
        assert(n_entry->key == (pos.st->hash>>32));

        tte = n_entry;

        Position iter_pos = pos;
        int o_ply=search.ply;
        if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
            int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
            target_depth = mate_in;
            continue;
        }

        if (main_thread) {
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
                search.ply++;
                tte = TT_GetEntry(iter_pos.st->hash);
            }
            printf("\n");
            fflush(stdout);
        }
        search.ply = o_ply;

        if (timer_enabled) {
            clock_t end = clock();
            double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
            double time_this_iter = ((double) (end - start_this_iter)) / CLOCKS_PER_SEC;
            if (search_state.fixed_movetime == 0 && extension < time_left * 0.05) {
                if (depth >= 4 && abs(eval_at_beginning_of_iter - eval) > 150) {
                    // check if you can alot a little extra time
                    if ((time_left - time_used_total) > time_left * 0.03) {
                        extension += time_left * 0.03;
                        search_state.time_max += time_left * 0.03;
                        if (increment != 0 && time_left - search_state.time_max > increment/2.0) {
                            extension += MIN(time_left - search_state.time_max,increment);
                            search_state.time_max += extension;
                        }
                    }
                }
            } if (search_state.time_max - time_used_total <= 0 && main_thread) {
                break;
            }
        }
    }

    tte = TT_GetEntry(pos.st->hash);
    assert(TT_GetNodeType(tte) == BOUND_EXACT);
    if (main_thread) {
        printf("\n");
        if (extension) {
            printf("Extended search by %f seconds\n", extension);
        }

        // printf("Searched %d nodes in %f seconds\n", total_searched, time_used_total);
        // printf("Evaluated %d positions\n", evaluated_positions);

        // TT_DebugOutput();
        // printf("Best move has eval: %d\n", pos.turn == WHITE ? eval : -eval);
        // printf("Missed windows: %d\n", missed_windows);
        // printf("Transpositions: %d\n", transpositions);

        // if (!tte) {
        //     printf("Something not good has happened!\n");
        // }    
        if (!stopped) {
            stop_search_threads();
        }
    }

}


static inline int score_move(SearchProps *search, U16 move, U16 prev_best) {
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
        score += PositionGetPiece(search->pos, to_sqr(move)) + promo_type;
        return score;
    }

    // would literally be SO FUCKING EASY TO ADD STATIC EXCHANGE EVALUATION HERE!!!

    // capture
    // doesnt include en passant
    if (get_bit(search->pos->pieceBB[ANY],to_sqr(move))) {
        int capture_score = StaticExchangeEvaluation(search->pos,move,search->pos->turn);
        // int capture_score = MVV_LVA[PositionGetPiece(pos, to_sqr(move))][PositionGetPiece(pos, from_sqr(move))];
        if (capture_score >= 0) {
            return capture_score + 50000;
        } else {
            return 25000 + capture_score;
        }
    }
    // killer moves
    if (move == search->killer_moves[search->ply][0]) {
        return 30003;
    } else if (move == search->killer_moves[search->ply][1]) {
        return 30002;
    } else if (move == search->killer_moves[search->ply][2]) {
        return 30001;
    }
    
    return search->history_moves[search->pos->turn][PositionGetPiece(search->pos, from_sqr(move))][to_sqr(move)];
    // return 0;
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


// we need this to NOT use qsort!!! This like, absolutely needs to be done inplace!!!
static inline void GenerateMoveScores(SearchProps *search, Moves *moves, move_order_node *scores, U16 prev_best) {
    for (int ind=0; ind<moves->count; ind++) {
        scores[ind].move = moves->moves[ind];
        scores[ind].score = score_move(search, moves->moves[ind], prev_best);
    }

    // qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
    // for (int ind=0; ind<moves->count; ind++) {
    //     moves->moves[ind] = move_scores[ind].move;
    // }
}

static void GenerateThreatScores(Position *pos, Moves* moves, move_order_node *scores, U16 prev_best) {
    for (int ind=0; ind<moves->count; ind++) {
        U16 move = moves->moves[ind];
        scores[ind].move = moves->moves[ind];
        if (move == prev_best) {
            scores[ind].score = 50000;
        } else {
            // scores[ind].score = StaticExchangeEvaluation(&pos, move, pos.turn);
            scores[ind].score = MVV_LVA[PositionGetPiece(pos, to_sqr(move))][PositionGetPiece(pos, from_sqr(move))];
        // } else {
            // scores[ind].score = 0;
        }
    }

    // qsort(move_scores, moves->count, sizeof(move_order_node), move_compare_maximize);
    // for (int ind=0; ind<moves->count; ind++) {
    //     moves->moves[ind] = move_scores[ind].move;
    // }
}

// Double check that TT eval is stored objectively and not relative to playing side!!!
static inline U16 SelectSort(int ind, Moves *moves, move_order_node *scores) {
    int best_ind = ind;
    for (int i=ind+1; i<moves->count; i++) {
        if (scores[i].score > scores[best_ind].score) {
            best_ind = i;
        }
    }

    move_order_node temp_node = scores[ind];
    scores[ind] = scores[best_ind];
    scores[best_ind] = temp_node;
    return scores[ind].move;
}

static inline void check_time() {
    if (timer_enabled == 0) {
        return;
    }
    clock_t end = clock();
    double time_used = ((double) (end - start)) / CLOCKS_PER_SEC;
    if (time_used >= search_state.time_max) {
        stop_search_threads();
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


static inline int Quiescence(SearchProps *search, int alpha, int beta, int depth) {
    int best_eval = -INF;
    int stand_pat = EVAL_NONE;
    U16 best_move = MOVE_NONE;

    Position *pos = search->pos;

    if (IsDeadDraw(pos) || IsRepitition(pos,2)) {
        return 0;
    }

    // TT_Entry *tte = TT_GetEntry(pos.st->hash);
    // if (tte) {
    //     NodeType type = TT_GetNodeType(tte);
    //     if (type == BOUND_EXACT) {
    //         return tte->eval;
    //     } else if (type == BOUND_LOWER) {
    //         if (tte->eval >= beta) {
    //             return tte->eval;
    //         } if (tte->eval > alpha) {
    //             alpha = tte->eval;
    //             stand_pat = tte->eval;
    //             if (stand_pat >= beta) {
    //                 return stand_pat;
    //             }
    //         }
    //         best_move = tte->move;
    //         best_eval = stand_pat;
    //     } else if (type == BOUND_UPPER) {
    //         if (tte->eval < alpha) {
    //             return alpha;
    //         }
    //     }
    // }

    if (pos->st->is_check == 0) {
        if (stand_pat == EVAL_NONE) {
            stand_pat = FlatEvaluate(pos);
        }
        best_eval = stand_pat;
        if (stand_pat >= beta) {
            return beta;
        } if (stand_pat > alpha) {
            alpha = stand_pat;
        }
    }

    move_order_node move_scores[218];
    Moves moves;
    if (pos->st->is_check==0) {
        moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_CAPTURE);
        GenerateThreatScores(pos, &moves,move_scores,best_move);
    } else {
        // if (depth > 8) {
        //     return stand_pat != EVAL_NONE ? stand_pat : FlatEvaluate(&pos);
        // }
        moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_EVASION);
        if (moves.count == 0) {
            return eval_mated_in(search->ply);
        }
        GenerateMoveScores(search, &moves,move_scores,best_move);
    }

    
    for (int ind=0; ind<moves.count; ind++) {
        U16 move = SelectSort(ind,&moves,move_scores);
        // if (pos.st->is_check == 0) {
        if (StaticExchangeEvaluation(pos, move, pos->turn) < 0) {
            continue;
        }
        // }

        PositionMakeMove(pos, move);
        search->ply++;
        int eval = -Quiescence(search,-beta, -alpha, depth+1);
        PositionUnmakeMove(pos);
        search->ply--;
        if (eval > best_eval) {
            best_eval = eval;
            if (eval > alpha) {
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
    // Moves moves = PositionGenerateMoves(GetSearchPosition(), GetSearchPosition()->turn, MOVE_TYPE_NORMAL);
    // if (moves.count == 0) {
    //     printf("No legal moves.\n");
    // } else {
    //     U16 best_move = MOVE_NONE;
    //     TT_Entry *tte = TT_GetEntry(GetSearchPosition()->st->hash);
    //     if (tte) {
    //         best_move = tte->move;
    //     }
    //     move_order_node move_scores[218];
    //     GenerateMoveScores(&moves,move_scores,best_move);
    //     for (int ind=0; ind<moves.count; ind++) {
    //         U16 move = SelectSort(ind,&moves,move_scores);

    //         output_move_str(move);
    //         printf(": %d\n",move_scores[ind].score);
    //     }
    // }

}


static inline int Search(SearchProps *search, int alpha, int beta, int depth, int null_search) {
    if (search->main_thread) {
        check_time();
    }
    if (stopped) {
        ExitThread(0);
    }

    Position *pos = search->pos;
    
    assert(alpha < beta);
    total_searched++;


    if (depth <= 0) {
        return Quiescence(search,alpha, beta, 0);
    }

    if (search->ply != 0 && IsRepitition(pos,2)) {
        return 0;
    }

    int new_depth = DEPTH_NONE;
    U16 best_move = MOVE_NONE;
    int best_eval = -INF;
    int storePV=0;
    
    int zwSearch = (beta-alpha <= 1);

    // retrieve hash table entry
    TT_Entry *tte = TT_GetEntry(pos->st->hash);
    int node_type=DONT_EXIST;
    if (tte) {
        assert(tte->key == (pos->st->hash>>32));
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
                if (tte->eval < alpha) {
                    return alpha;
                }
            }
        }

    }

    // futility pruning
    // if (zwSearch && depth >= 5 && pos.piece_count_total >= 5 && pos.st->is_check == 0 && pos.st->captured == 0 && ply) {
    //     int futility_eval = best_eval;
    //     if (best_eval == -INF) {
    //         if (pos.st->static_eval == EVAL_NONE) {
    //             pos.st->static_eval = FlatEvaluate(&pos);
    //         }
    //         futility_eval = pos.st->static_eval;
    //     }
    //     if (futility_eval + 1000 < alpha) {
    //         depth--;
    //         if (futility_eval + 1500 < alpha) {
    //             return futility_eval;
    //         }
    //     }
    // }

    // TODO: bot can't detect threefold!!!
    // null pruning
    if (pos->piece_count_total >= 5 && depth >= NULL_PRUNE_DEPTH && pos->st->is_check == 0) {
        PositionMakeNullMove(pos);
        search->ply++;
        int R = 3;
        int null_eval = -Search(search, -beta, -beta+1, depth-R-1, 1);
        PositionUnmakeNullMove(pos);
        search->ply--;
        if (stopped) {
            ExitThread(0);
        }
        if (null_eval >= beta) {
            return beta;
        }
    }

    // movegen
    Moves moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_NORMAL);
    if (moves.count == 0) {
        if (pos->st->is_check == 0) {
            return 0;
        } else {
            return eval_mated_in(search->ply);
        }
    }
    move_order_node move_scores[218];
    GenerateMoveScores(search,&moves,move_scores,best_move);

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
        U16 move = SelectSort(ind,&moves,move_scores);

        PieceType move_piece = PositionGetPiece(pos, from_sqr(move));
        // int static_eval=EVAL_NONE;
        // if (PositionGetPiece(&pos, to_sqr(move))) {
        //  static_eval = StaticExchangeEvaluation(&pos, move, pos.turn);
        // }
        PositionMakeMove(pos, move);
        search->ply++;
        const int was_capture = pos->st->captured;
        if (IsDeadDraw(pos) || IsRepititionWithinSearch(pos,search->start_ply)) {
            score=0;
        } else {
            // best move not found yet
            // int full_search_node_count = 4;
            if (best_eval < alpha && (zwSearch==0 || ind < 4)) {
                score = -Search(search,-beta,-alpha,new_depth,null_search);
            } else {
                int depth_to_search = new_depth;
                if (depth >= LMR_REDUCTION_LIMIT && pos->st->is_check == 0 && zwSearch != 0 && !was_capture) {
                    depth_to_search--;
                    if (ind > 8) {
                        depth_to_search -= (ind-5)/3;
                    }
                }
                // if (zwSearch)
                // Zero window search
                // if (depth >= LMR_REDUCTION_LIMIT && ind >= LMR_FULL_DEPTH_MOVES && pos->st->is_check == 0 && zwSearch!=0 && !was_capture) {
                //     // reduced depth zws
                //     int r = 1;
                //     if (ind >= 10) {
                //         r += (ind-7)/3;
                //     }
                //     score = -Search(pos,main_thread,-alpha-1,-alpha,new_depth-r,null_search);
                // } else {
                //     score = alpha+1;
                // } if (score > alpha) {
                score = -Search(search,-alpha-1,-alpha,depth_to_search,null_search);
                // }
                if (score > alpha) {
                    // if (depth_to_search != new_depth) {
                        // score = -Search(pos,main_thread,-alpha-1,-alpha,new_depth,null_search);
                    // } if (score > alpha) {
                        score = -Search(search,-beta,-alpha,new_depth,null_search);
                    // }
                }
            }
        }
        // do a full search on:
        // 1. the first move in pv node
        // 2. pv nodes that fail high on the zero window
        PositionUnmakeMove(pos);
        search->ply--;

        if (stopped) {
            ExitThread(0);
        }

        if (score > best_eval) {
            best_eval = score;
            best_move = move;

            if (best_eval > alpha) {
                storePV= 1;
                if (was_capture == 0 && null_search == 0) {
                    search->history_moves[pos->turn][move_piece][to_sqr(move)] += depth*depth;
                }
                alpha = best_eval;

                if (best_eval >= beta) {
                    storePV = 0;
                    if ((pos->st+1)->captured == 0 && null_search == 0) {
                        search->killer_moves[search->ply][2] = search->killer_moves[search->ply][1];
                        search->killer_moves[search->ply][1] = search->killer_moves[search->ply][0];
                        search->killer_moves[search->ply][0] = move;
                    }
                    break;
                }
            }
        }
    }

    if (stopped) {
        ExitThread(0);
    }

    if (null_search == 0 && (storePV || best_eval >= beta)) {
        TT_Entry new_entry;
        NodeType type = storePV ? BOUND_EXACT : best_eval >= beta ? BOUND_LOWER : BOUND_UPPER;
        new_entry = CreateTTEntry(pos->st->hash, best_move, best_eval, (U8)depth, type);
        TT_SetEntry(new_entry,pos->st->hash);
    }

    return best_eval;
}
