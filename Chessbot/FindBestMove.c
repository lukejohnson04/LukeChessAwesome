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
static int missed_windows=0;

int stopped=0;
static int timer_enabled=0;
clock_t start;

GlobalSearchState search_state;
int pvSearches=0;

typedef struct {
    int score;
    U16 move;
} move_order_node;


typedef struct SearchProps {
    Position *pos;
    int main_thread;
    int ply;
    int start_ply;
    // do we fr need 256 ply lol????
    U16 killer_moves[128][3];
    // THERE ARE ONLY 6 PIECES IN A CHESS GAME NOT 7 LMFAO
    int history_moves[2][64][64];
} SearchProps;

void ClearKillersAndHistory(SearchProps *props) {
    memset(props->killer_moves,0,128*3*sizeof(U16));
    memset(props->history_moves,0,2*64*64*sizeof(int));
}


Position *GetSearchPosition() {
    static Position global_position;
    return &global_position;
}


typedef struct PV_LINE {
    int len;
    // max depth of 60
    U16 moves[128];
} PV_LINE;



static inline int score_move(SearchProps *search, U16 move, U16 pv_move, U16 tt_move, int is_pv, int alpha, int beta, int is_null_move, int depth);
static inline void quicksort(move_order_node* scores, Moves *moves, int first, int last);
static inline int Search(SearchProps *search, int alpha, int beta, int depth, int null_search, PV_LINE *p_line, int is_pv, int extensions);
static void OrderMoves(Moves* moves, U16 prev_best);
static inline int Quiescence(SearchProps *search, int alpha, int beta, int depth);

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
}


static HANDLE search_threads[NUM_THREADS];
static PV_LINE thread_pvs[NUM_THREADS];

inline void stop_search_threads() {
    stopped=1;

    clock_t end = clock();
    double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
    TT_Entry *tte = TT_GetEntry(GetSearchPosition()->st->hash);
    printf("\nFound move in %f seconds\n\r",time_used_total);
    assert(tte!=NULL);
    if (thread_pvs[0].moves[0] == MOVE_NONE) {
        BestMoveOutput(tte->move);
    } else {
        assert(tte->move == thread_pvs[0].moves[0]);
        BestMoveOutput(thread_pvs[0].moves[0]);
    }
    // printf("Transposition table is %f full\n",TT_GetFullness()*100.0);
    // printf("Transposition table has %d entries\n",TT_GetEntryCount());
#ifdef DEBUG
    printf("%d principal variation searches\n",pvSearches);
    printf("%d transpositions\n",transpositions);
    printf("%d missed windows\n",missed_windows);
#endif
    TT_DebugOutput();

    // printf("%d pawn transpositions out of %d retrievals\n",pawn_transpositions,pawn_retrievals);
    fflush(stdout);
}

DWORD WINAPI search_thread_start(void *args) {
    int thread_num = *(int*)args;
    free(args);

    IterativeDeepSearch(thread_num);

    return 0;
}


void start_search_threads(U32 white_time_ms, U32 black_time_ms, U32 white_increment_ms, U32 black_increment_ms, int fixed_movetime, int search_depth) {
    search_state.white_time_ms = white_time_ms;
    search_state.black_time_ms = black_time_ms;
    search_state.white_increment_ms = white_increment_ms;
    search_state.black_increment_ms = black_increment_ms;
    search_state.fixed_movetime = fixed_movetime;
    search_state.search_depth = search_depth;
    search_state.time_max = 0.0;

    pvSearches=0;
    start = clock();

    stopped = 0;    
    total_searched = 0;
    transpositions=0;

    TT_ClearDebugInfo();

    memset(thread_pvs,0,sizeof(PV_LINE)*NUM_THREADS);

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


void IterativeDeepSearch(int thread_num) {
    int eval=INF;
    int depth=1;
    int main_thread = thread_num == 0;

    Position pos = *GetSearchPosition();

    // search length
    timer_enabled = 1;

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
                search_state.time_max = time_left * 0.062 + increment * 0.92;
                search_state.time_max = MIN(time_left,search_state.time_max);
            }
        }
    } else {
        search_state.time_max = 0;
        time_left = 0;
    }

    int target_depth = search_state.search_depth == 0 ? 60 : search_state.search_depth;
    int alpha = -INF;
    int beta = INF;
    evaluated_positions = 0;


    int eval_at_beginning_of_iter=EVAL_NONE;
    double extension=0;
    if (main_thread && timer_enabled) {
        printf("Allocating %f seconds\n", search_state.time_max);
    }
    //U16 prev_move;
    int print_eval = INF;
    SearchProps search;
    search.pos = &pos;
    search.main_thread = main_thread;
    search.ply = 0;
    search.start_ply = pos.ply;
    ClearKillersAndHistory(&search);

    // plus minus
    int starting_window_size = 150;
    int window_size = starting_window_size;
    alpha = -INF;
    beta = INF;
    int prev_iter_eval=EVAL_NONE;
    for (; depth <= target_depth; depth++) {
        thread_pvs[thread_num].len = depth;
        if (stopped) {
            ExitThread(0);
            break;
        }
        // sort best moves
        clock_t start_this_iter = clock();
        eval_at_beginning_of_iter = eval;
        U64 hash = pos.st->hash;
        alpha = -INF;
        beta = INF;
        eval = Search(&search, alpha, beta, depth, 0, &thread_pvs[thread_num], 1, 0);
        if (!stopped) {
            print_eval = eval;
        }

        // if (depth > 3) {
        //     if (eval < alpha || eval >= beta) {
        //         printf("Missed window: Eval is %d alpha is %d beta is %d\n",eval,alpha,beta);
        //         window_size *= 2;
        //         if (eval < alpha) {
        //             beta = alpha;
        //             alpha = alpha - window_size*2;
        //         } else if (eval >= beta) {
        //             alpha = beta-1;
        //             beta = alpha + window_size*2;
        //         }
        //         missed_windows++;
        //         depth--;
        //         continue;
        //     } else {
        //         window_size = starting_window_size;
        //         alpha = eval - window_size;
        //         beta = eval + window_size;
        //         prev_iter_eval = eval;
        //     }
        // } else {
        //     alpha = -INF;
        //     beta = INF;
        //     prev_iter_eval = eval;
        // }

        if (main_thread) {
            printf("info depth %d ",depth);
            if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
                int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
                printf("score mate %d ",mate_in);
            } else {
                printf("score cp %d ",print_eval/10);
            }
            printf("nodes %d", total_searched);
            fflush(stdout);
        }

        Position iter_pos = pos;
        int o_ply=search.ply;
        if (eval >= INF_FLOOR || eval <= -INF_FLOOR) {
            int mate_in = ((eval >= INF_FLOOR ? INF : -INF) - eval)/2;
            target_depth = mate_in;
            continue;
        }

        if (main_thread) {
            printf (" pv ");
            // shorter variations happen if transposiiton table stores a move from the pv
            for (int i=0; i<thread_pvs[thread_num].len; i++) {
                output_move_str(thread_pvs[thread_num].moves[i]);
                printf(" ");
                PositionMakeMove(&iter_pos,thread_pvs[thread_num].moves[i]);
                search.ply++;
            }
            for (search.ply; search.ply < depth; ) {
                tte = TT_GetEntry(iter_pos.st->hash);
                if (!tte) {
                    printf("principle variation ran out!\n");
                    break;
                }

                if (tte->move == MOVE_NONE || tte->move == MOVE_NULL) {
                    break;
                }
                output_move_str(tte->move);
                printf(" ");
                PositionMakeMove(&iter_pos,tte->move);
                search.ply++;
            }
            printf("\n");
            fflush(stdout);
        }
        search.ply = o_ply;

        if (timer_enabled && main_thread) {
            clock_t end = clock();
            double time_used_total = ((double) (end - start)) / CLOCKS_PER_SEC;
            double time_this_iter = ((double) (end - start_this_iter)) / CLOCKS_PER_SEC;
            if (search_state.fixed_movetime == 0 && extension < time_left * 0.075) {
                if (depth >= 6 && abs(eval_at_beginning_of_iter - eval) > 1000) {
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
            } if (search_state.time_max - time_used_total <= 0) {
                break;
            }
        }
        total_searched=0;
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


static inline int score_move(SearchProps *search, U16 move, U16 pv_move, U16 tt_move, int is_pv, int alpha, int beta, int is_null_move, int depth) {
    // if its primary variation put it first
    assert(move != MOVE_NONE);
    if (move == pv_move) {
        return 6000000;
    }
    if (move == tt_move) {
        return 5000000;
    }

    // promotions
    if (get_special_type(move) == PROMOTION) {
        int score = 750000;
        int promo_type = get_promotion_type(move);
        // they're actually naturally sorted by value
        score += 2*get_piece_value(PositionGetPiece(search->pos, to_sqr(move))) + get_piece_value(promo_type);
        return score;
    }

    // capture
    if (get_special_type(move) == EN_PASSANT) {
        // don't want to add en passant to static eval lol
        return 45000;
    }
    if (get_bit(search->pos->pieceBB[ANY],to_sqr(move))) {
        int capture_score;
        // SEE with MVV_LVA as tiebreaker (so it searches taking queen with pawn before taking with queen etc)
        capture_score = StaticExchangeEvaluation(search->pos,move,search->pos->turn)*10 + MVV_LVA[PositionGetPiece(search->pos, to_sqr(move))][PositionGetPiece(search->pos, from_sqr(move))];

        if (capture_score > 0) {
            return capture_score + 50000;
        } else if (capture_score == 0) {
            return 45000;
        } else if (capture_score < 0) {
            return capture_score;
        }
    }

    // killer moves
    if (move == search->killer_moves[search->ply][0] || move == search->killer_moves[search->ply][1] || move == search->killer_moves[search->ply][2]) {
        return 30000;
    }
    
    int history = search->history_moves[search->pos->turn][from_sqr(move)][to_sqr(move)];
    // if (history < 400 && is_pv) {
    //     PositionMakeMove(search->pos,move);
    //     search->ply++;
    //     // int eval = -Quiescence(search, -beta,-alpha, 0);
    //     int eval = -FlatEvaluate(search->pos);
    //     PositionUnmakeMove(search->pos);
    //     search->ply--;
    //     int relative_score = (eval - (alpha == -INF ? 0 : alpha)) * 10;
    //     if (relative_score > 0) {
    //         return relative_score + history;
    //     } else {
    //         return relative_score;
    //     }
    // }
    return history;
}



static inline int move_compare_maximize(const void* a, const void* b) {
    const move_order_node *A = a, *B = b;
    return (A->score < B->score) - (A->score > B->score);
}

void add_killer(U16 *killers, U16 move) {
    if (killers[0] == MOVE_NONE) {
        killers[0] = move;
    } else if (killers[1] == MOVE_NONE) {
        killers[1] = move;
    } else if (killers[2] == MOVE_NONE) {
        killers[2] = move;
    }
}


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
static inline void GenerateMoveScores(SearchProps *search, Moves *moves, move_order_node *scores, U16 pv_move, U16 tt_move, int is_pv, int alpha, int beta, int is_null_move, int depth) {
#ifdef DEBUG
    int found=0;
#endif
    for (int ind=0; ind<moves->count; ind++) {
        scores[ind].move = moves->moves[ind];
    #ifdef DEBUG
        if (scores[ind].move == tt_move) {
            found=1;
        }
    #endif
        scores[ind].score = score_move(search, moves->moves[ind], pv_move, tt_move, is_pv, alpha, beta, is_null_move, depth);
    }
#ifdef DEBUG
    if ((found || tt_move == MOVE_NONE) == 0) {
        DebugOutputPosition(search->pos);
        output_move_str(tt_move);
        printf(" is not a move in this position!\n");
        assert(0);
    }
#endif
}

static void GenerateThreatScores(Position *pos, Moves* moves, move_order_node *scores) {
    for (int ind=0; ind<moves->count; ind++) {
        U16 move = moves->moves[ind];
        scores[ind].move = moves->moves[ind];
        scores[ind].score = StaticExchangeEvaluation(pos, move, pos->turn);
        // scores[ind].score = MVV_LVA[PositionGetPiece(pos, to_sqr(move))][PositionGetPiece(pos, from_sqr(move))];
        if (get_special_type(move) == PROMOTION) {
            scores[ind].score += get_piece_value(get_promotion_type(move));
        }
    }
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



static inline int Quiescence(SearchProps *search, int alpha, int beta, int depth) {
    int stand_pat = -INF;
    U16 best_move = MOVE_NONE;

    Position *pos = search->pos;

    if (IsDeadDraw(pos) || IsRepititionWithinSearch(pos,search->start_ply) || IsRepitition(pos,2)) {
        return 0;
    }
    
    stand_pat = FlatEvaluate(pos);
    if (stand_pat >= beta) {
        return beta;
    } else if (stand_pat > alpha) {
        alpha = stand_pat;
    }

    move_order_node move_scores[218];
    Moves moves;
    if (pos->st->is_check==0) {
        moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_CAPTURE);
        GenerateThreatScores(pos, &moves,move_scores);
    } else {
        moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_EVASION);
        // GenerateMoveScores(search, &moves, move_scores, MOVE_NONE, best_move, 0, 0, 0, 0, 0);
    }

    if (moves.count == 0) {
        if (pos->st->is_check) {
            return eval_mated_in(search->ply);
        } else {
            return stand_pat;
        }
    }

    for (int ind=0; ind<moves.count; ind++) {
        U16 move = moves.moves[ind];//pos->st->is_check == 0 && 1 == 2 ? SelectSort(ind,&moves,move_scores) : moves.moves[ind];

        // don't do this in the endgame!
        if (pos->st->is_check == 0) {
            if (move_scores[ind].score < 0) {
                continue;
            }
            if (search->pos->piece_count_total > 5) {
                if (stand_pat + move_scores[ind].score + 2000 < alpha) {
                    if (depth == 0) {
                        // printf("stand: %d stand+move: %d alpha: %d\n",stand_pat,stand_pat + move_scores[ind].score + 2000,alpha);
                        continue;
                    }
                }
            }
            // int seeval = StaticExchangeEvaluation(pos, move, pos->turn);
        }
    #ifdef DEBUG
        if (pos->st->is_check==0 && PositionGetPiece(pos,to_sqr(move)) == PIECE_NONE && get_special_type(moves.moves[ind]) != EN_PASSANT) {
            DebugOutputPosition(pos);
            output_move_str(move);
            assert(1==0);
        }
    #endif

        PositionMakeMove(pos, move);
        search->ply++;
        int eval = -Quiescence(search, -beta, -alpha, depth+1);
        PositionUnmakeMove(pos);
        search->ply--;
        if (eval > alpha) {
            alpha = eval;
            if (eval >= beta) {
                return beta;
            }
        }
    }

    return alpha;
}

void DebugQueiscence() {
    SearchProps search;
    search.ply=0;
    search.start_ply=0;
    search.main_thread=0;
    search.pos = GetSearchPosition();
    ClearKillersAndHistory(&search);

    int eval = Quiescence(&search,-INF,INF,0);
    printf("Quiescence eval: %d\n",GetSearchPosition()->turn == WHITE ? eval : -eval);
}


void DebugOutputMoveScores() {
    int move_type = MOVE_TYPE_NORMAL;
    Moves moves = PositionGenerateMoves(GetSearchPosition(), GetSearchPosition()->turn, move_type);

    if (moves.count == 0) {
        printf("No legal moves.\n");
    } else {
        U16 best_move = MOVE_NONE;
        TT_Entry *tte = TT_GetEntry(GetSearchPosition()->st->hash);
        if (tte) {
            best_move = tte->move;
        }
        move_order_node move_scores[218];
        SearchProps search;
        search.pos = GetSearchPosition();
        search.ply=0;
        search.start_ply=0;
        ClearKillersAndHistory(&search);
        if (move_type == MOVE_TYPE_CAPTURE) {
            GenerateThreatScores(GetSearchPosition(), &moves,move_scores);
        } else {
            GenerateMoveScores(&search,&moves,move_scores,MOVE_NONE,best_move,1,-INF,INF,0,0);
        }
        for (int ind=0; ind<moves.count; ind++) {
            U16 move = SelectSort(ind,&moves,move_scores);

            output_move_str(move);
            printf(": %d\n",move_scores[ind].score);
        }
    }
}

static int zwSearch(SearchProps *search, int beta, int depth, int is_null_move, int extensions) {
    if (search->main_thread) {
        check_time();
    }
    if (stopped) {
        ExitThread(0);
    }

    Position *pos = search->pos;
    total_searched++;

    if (extensions < 16) {
        if (pos->st->is_check) {
            extensions++;
            depth++;
        } else if (search->ply && PositionGetPiece(pos,to_sqr(pos->st->last_move)) == PAWN) {
            int rank = (to_sqr(pos->st->last_move)/8);
            if (rank == 1 || rank == 6) {
                extensions++;
                depth++;
            }
        }
    }

    if (depth <= 0) {
        return Quiescence(search, beta - 1, beta, 0);
    }

    if (search->ply != 0 && IsRepitition(pos,2)) {
        return 0;
    }

    TT_Entry *tte = TT_GetEntry(pos->st->hash);
    U16 best_move=MOVE_NONE;
    int best_eval=-INF;
    if (tte) {
        best_move = tte->move;
        NodeType type = TT_GetNodeType(tte);
        if (tte->depth >= depth) {
            if (type == BOUND_EXACT) {
                transpositions++;
                return tte->eval;
            } else if (type == BOUND_LOWER) {
                if (tte->eval >= beta) {
                    transpositions++;
                    return tte->eval;
                }
                best_eval = tte->eval;
            } else if (type == BOUND_UPPER) {
                if (tte->eval < beta) {
                    transpositions++;
                    return tte->eval;
                }
            }
        }
    }

    // null pruning
    if (pos->piece_count_total >= 5 && depth >= NULL_PRUNE_DEPTH && pos->st->is_check == 0) {
        PositionMakeNullMove(pos);
        search->ply++;
        int R = 2;
        int null_eval = -zwSearch(search, 1-beta, depth-R-1,1,0);
        PositionUnmakeNullMove(pos);
        search->ply--;
        if (stopped) {
            ExitThread(0);
        }
        if (null_eval >= beta) {
            return beta;
        } else if (null_eval > beta - 100) {
            depth--;
        }
    }

    move_order_node move_scores[218];
    Moves moves = PositionGenerateMoves(pos, pos->turn, MOVE_TYPE_NORMAL);
    if (moves.count == 0) {
        if (pos->st->is_check == 0) {
            return 0;
        } else {
            return eval_mated_in(search->ply);
        }
    }
    GenerateMoveScores(search,&moves,move_scores,MOVE_NONE,best_move,0,0,0,is_null_move,0);
    
    int fail_high=0;


    for (int ind=0; ind<moves.count; ind++) {
        U16 move = SelectSort(ind,&moves,move_scores);
        U16 from, to;
        from = from_sqr(move);
        to = to_sqr(move);
        PieceType move_piece = PositionGetPiece(pos, from);
        PositionMakeMove(pos,move);
        search->ply++;

        int was_capture = pos->st->captured;
        int R = 0;

        if (pos->st->is_check == 0 && depth >= 2 && ind >= LMR_FULL_DEPTH_MOVES && (!was_capture || move_scores[ind].score < 0)) {
            R++;
            // if (ind > 15) {
            //     R++;
            // }
            // if (ind < 10) {
            //     R++;
            // } else {
                // R += 2;//depth / 3;
                // if (move_scores[ind].score < 100) {
                //     R++;
                // }
            // }
        }

        int eval = -zwSearch(search,1-beta,depth-R-1,is_null_move,extensions);
        if (eval >= beta && R != 0) {
            eval = -zwSearch(search,1-beta,depth-1,is_null_move,extensions);
        }
        PositionUnmakeMove(pos);
        search->ply--;

        if (stopped) {
            ExitThread(0);
        }

        if (eval >= beta) {
            if (was_capture == 0) {
                search->history_moves[pos->turn][from][to] += depth*depth;
                
                add_killer(search->killer_moves[search->ply],move);
            }
            fail_high = 1;
            best_move = move;
            break;
        }
        if (eval > best_eval) {
            best_eval = eval;
            best_move = move;
        }
    }

    {
        NodeType type = fail_high ? BOUND_LOWER : BOUND_UPPER;
        int stored_eval;
        if (fail_high) {
            stored_eval = beta;
        } else {
            stored_eval = beta - 1;
        }
        TT_SetEntry(pos->st->hash, best_move, stored_eval, (U8)depth, type);
        if (fail_high) {
            return beta;
        }
    }

    return beta-1;
}

// is_pv means the parent search hasn't found a move above alpha yet
static int Search(SearchProps *search, int alpha, int beta, int depth, int null_search, PV_LINE *p_line, int is_pv, int extensions) {
    PV_LINE line = {0};

    if (search->main_thread) {
        check_time();
    }
    if (stopped) {
        ExitThread(0);
    }

    Position *pos = search->pos;
    
    assert(alpha < beta);
    total_searched++;
    pvSearches++;

    if (extensions < 16) {
        if (pos->st->is_check) {
            extensions++;
            depth++;
        } else if (search->ply && PositionGetPiece(pos,to_sqr(pos->st->last_move)) == PAWN) {
            int rank = (to_sqr(pos->st->last_move)/8);
            if (rank == 1 || rank == 6) {
                extensions++;
                depth++;
            }
        }
    }
    if (depth <= 0) {
        return Quiescence(search, alpha, beta, 0);
    }

    if (search->ply != 0 && IsRepitition(pos,2)) {
        return 0;
    }

    U16 best_move = MOVE_NONE;
    int best_eval = -INF;
    int storePV=0;

    // retrieve hash table entry
    TT_Entry *tte = TT_GetEntry(pos->st->hash);
    U16 tt_move = MOVE_NONE;
    // U16 pv_move = MOVE_NONE;
    int node_type=DONT_EXIST;
    if (tte) {
        node_type = TT_GetNodeType(tte);
        // TODO: see if it improves if we only take
        // best move in bound_lower!
        tt_move = tte->move;
        if (tte->depth >= depth) {
            if (node_type == BOUND_EXACT) {
                p_line->len=0;
                p_line->moves[0] = tt_move;
                transpositions++;
                return tte->eval;
            } else if (node_type == BOUND_LOWER) {
                if (tte->eval >= beta) {
                    transpositions++;
                    return tte->eval;
                } else if (tte->eval > alpha) {
                    alpha = tte->eval;
                    storePV=1;
                }
                best_eval = tte->eval;
            } else if (node_type == BOUND_UPPER) {
                if (tte->eval <= alpha) {
                    transpositions++;
                    return alpha;
                }
            }
        }
    }
    best_move = tt_move;
    int new_depth = depth-1;
    int null_eval=-INF;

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
    GenerateMoveScores(search,&moves,move_scores, MOVE_NONE, tt_move, pos->piece_count_total>=5 && depth >= 5, alpha, beta, 0, depth);

    int score;
    for (int ind=0; ind<moves.count; ind++) {
        U16 move = SelectSort(ind,&moves,move_scores);
        
        U16 from, to;
        from = from_sqr(move);
        to = to_sqr(move);
        PieceType move_piece = PositionGetPiece(pos, from);
        PositionMakeMove(pos, move);
        search->ply++;
        const int was_capture = pos->st->captured;
        if (IsDeadDraw(pos) || IsRepititionWithinSearch(pos,search->start_ply)) {
            score=0;
        } else {
            // best move not found yet
            if (best_eval < alpha) {
                score = -Search(search,-beta,-alpha,depth-1,null_search,&line,is_pv,extensions);
            } else {
                score = -zwSearch(search,-alpha,depth-1,0,extensions);
                if (score > alpha) {
                    score = -Search(search,-beta,-alpha,depth-1,null_search,&line,0,extensions);
                }
            }
        }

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
                alpha = best_eval;

                if (best_eval >= beta) {
                    storePV = 0;
                    if (was_capture == 0) {
                        search->history_moves[pos->turn][from][to] += depth*depth;

                        add_killer(search->killer_moves[search->ply],move);
                    }
                    break;
                }
            }
        }
    }

    if (stopped) {
        ExitThread(0);
    }

    if (storePV) {
        p_line->moves[0] = best_move;
        memcpy(p_line->moves+1,line.moves,line.len * sizeof(U16));
        p_line->len = line.len+1;
    }

    NodeType type = storePV ? BOUND_EXACT : best_eval >= beta ? BOUND_LOWER : BOUND_UPPER;
    int stored_eval;
    if (type == BOUND_LOWER) {
        stored_eval = beta;
    } else if (type == BOUND_UPPER) {
        stored_eval = alpha;
    } else {
        stored_eval = best_eval;
    }
    TT_SetEntry(pos->st->hash, best_move, stored_eval, (U8)depth, type);

    return best_eval;
}
