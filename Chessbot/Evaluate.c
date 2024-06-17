#include "Evaluate.h"
#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include "Types.h"
#include "Magic.h"
#include <assert.h>
#include "Transposition.h"
#include <time.h>

int evaluated_positions=0;
int pawn_transpositions=0;

// things that go into evaluation
// 1. material
// 2. pieces in center of board (besides rook)
// 3. pawns in center of board
// 4. pawns being close to promotion

// remember this is upside down!!!
static int opening_pawn_map[2][64] = {
    {
        0,0,0,0,0,0,0,0,
        9,9,9,9,9,9,9,9,
        2,3,3,4,4,3,3,2,
        1,2,4,8,8,4,2,1,
        1,2,4,8,8,4,2,1,
        1,2,3,3,3,3,2,1,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0
    },
    {
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,
        1,2,3,3,3,3,2,1,
        1,2,4,8,8,4,2,1,
        1,2,4,8,8,4,2,1,
        2,3,3,4,4,3,3,2,
        9,9,9,9,9,9,9,9,
        0,0,0,0,0,0,0,0
    }
};

static int endgame_pawn_map[2][64] = {
    {
        0,0,0,0,0,0,0,0,
        8,9,9,9,9,9,9,8,
        5,7,7,7,7,7,7,5,
        3,5,5,5,5,5,5,3,
        2,4,4,4,4,4,4,2,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0
    },

    {
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,
        2,4,4,4,4,4,4,2,
        3,5,5,5,5,5,5,3,
        5,7,7,7,7,7,7,5,
        8,9,9,9,9,9,9,8,
        0,0,0,0,0,0,0,0
    }
};

static U64 minor_piece_space[2] = {0ULL};


// for each gamestate and color
static U64 pawn_spans[64][2];
U64 passed_pawn_squares[2][64];
U64 neighbor_files[64];


static U8 bishop_control_map[64];

static int bishop_long_diag_bonus[64] = {
    0,0,0,0,0,0,0,0,
    0,6,0,0,0,0,6,0,
    0,0,6,0,0,6,0,0,
    0,0,0,6,6,0,0,0,
    0,0,0,6,6,0,0,0,
    0,0,6,0,0,6,0,0,
    0,6,0,0,0,0,6,0,
    0,0,0,0,0,0,0,0
};

static const U8 centralized_knight_map[] = {
    0,2,2,2,2,2,2,0,
    2,4,4,4,4,4,4,2,
    2,4,6,6,6,6,4,2,
    2,4,6,8,8,6,4,2,
    2,4,6,8,8,6,4,2,
    2,4,6,6,6,6,4,2,
    2,4,4,4,4,4,4,2,
    0,2,2,2,2,2,2,0
};

/*
static const U8 test_pawn_map[] = {
    0,0,0,0,0,0,0,0,
    1,1,1,1,1,1,1,1,
    2,3,3,3,3,3,3,2,
    2,3,4,8,8,4,3,2,
    2,3,4,8,8,4,3,2,
    2,3,3,3,3,3,3,2,
    1,1,1,1,1,1,1,1,
    0,0,0,0,0,0,0,0
};
*/


static U64 pawn_shield_squares[4];
static U64 castle_regions[4];

//static U8 moves_for_knight_to_reach[64][64];


static int chebyshev_dist[64][64];
static int in_attack_range[64][64];

static U64 king_attack_boxes[64];

static int get_chebyshev_dist(U16 sqr_1, U16 sqr_2) {
    return MAX(abs((sqr_1 % 8) - (sqr_2 % 8)), abs((sqr_1 / 8) - (sqr_2 / 8)));
}

static inline int is_near(U16 sqr, U16 king) {
    return chebyshev_dist[sqr][king] <= 4;
}

static inline U64 backwards_pawns_white(U64 pawns_w, U64 pawns_b) {
    U64 white_stops = pawns_w >> 8;
    
    U64 white_attack_spans = 0ULL;
    white_attack_spans |= (pawns_w & not_a_file) >> 1;
    white_attack_spans |= (pawns_w & not_h_file) << 1;
    white_attack_spans = span_front_north(white_attack_spans);
    
    U64 black_attack_spans = 0ULL;
    black_attack_spans |= (pawns_b & not_a_file) >> 1;
    black_attack_spans |= (pawns_b & not_h_file) << 1;
    black_attack_spans = span_front_south(black_attack_spans);

    return (white_stops & black_attack_spans & ~white_attack_spans) << 8;
}

static inline U64 backwards_pawns_black(U64 pawns_b, U64 pawns_w) {
    U64 black_stops = pawns_b << 8;
    
    U64 black_attack_spans = 0ULL;
    black_attack_spans |= (pawns_b & not_a_file) >> 1;
    black_attack_spans |= (pawns_b & not_h_file) << 1;
    black_attack_spans = span_front_south(black_attack_spans);
    
    U64 white_attack_spans = 0ULL;
    white_attack_spans |= (pawns_w & not_a_file) >> 1;
    white_attack_spans |= (pawns_w & not_h_file) << 1;
    white_attack_spans = span_front_north(black_attack_spans);

    return (black_stops & white_attack_spans & ~black_attack_spans) >> 8;
}


void EvalSystemInit() {
    const int opening_pawn_bonus = 1;
    const int endgame_pawn_bonus = 2;

    for (U16 file=0;file<4; file++) {
        for (U16 rank=0;rank<3;rank++) {
            U16 white_sqr = c4 + file + (rank*8);
            U16 black_sqr = c7 + file + (rank*8);
            set_bit(minor_piece_space[WHITE],white_sqr);
            set_bit(minor_piece_space[BLACK],black_sqr);
        }
    }

    for (int sqr=a8; sqr<=h1; sqr++) {
        for (int sqr2=a8; sqr2<=h1; sqr2++) {
            chebyshev_dist[sqr][sqr2] = get_chebyshev_dist((U16)sqr, (U16)sqr2);
            in_attack_range[sqr][sqr2] = is_near((U16)sqr, (U16)sqr2);
        }
        neighbor_files[sqr] = 0ULL;
        if (sqr % 8) {
            neighbor_files[sqr] |= fileBB(sqr%8-1);
        } if (sqr % 8 != 7) {
            neighbor_files[sqr] |= fileBB(sqr%8+1);
        }

        king_attack_boxes[sqr] = piece_attacks[KING][sqr];
        U64 iter = king_attack_boxes[sqr];
        while (iter) {
            U16 o_sqr = pop_lsb(&iter);
            
            if (o_sqr + 8 < 64)
                set_bit(king_attack_boxes[sqr],o_sqr+8);
            if (o_sqr - 8 >= 0)
                set_bit(king_attack_boxes[sqr],o_sqr-8);
            if ((o_sqr + 1) < 64 && (o_sqr + 1) % 8 != 0)
                set_bit(king_attack_boxes[sqr],o_sqr+1);
            if ((o_sqr - 1) >= 0 && (o_sqr - 1) % 8 != 7)
                set_bit(king_attack_boxes[sqr],o_sqr-1);
        }
        set_bit(king_attack_boxes[sqr],sqr);
        
        opening_pawn_map[WHITE][sqr] *= opening_pawn_bonus;
        opening_pawn_map[BLACK][sqr] *= opening_pawn_bonus;
        endgame_pawn_map[WHITE][sqr] *= endgame_pawn_bonus;
        endgame_pawn_map[BLACK][sqr] *= endgame_pawn_bonus;

        pawn_spans[sqr][WHITE] = span_front_north(square_bb(sqr));
        pawn_spans[sqr][BLACK] = span_front_south(square_bb(sqr));
        passed_pawn_squares[WHITE][sqr] = pawn_spans[sqr][WHITE];
        passed_pawn_squares[BLACK][sqr] = pawn_spans[sqr][BLACK];
        if (sqr % 8 != 0) {
            passed_pawn_squares[WHITE][sqr] |= pawn_spans[sqr][WHITE] >> 1;
            passed_pawn_squares[BLACK][sqr] |= pawn_spans[sqr][BLACK] >> 1;
        } if (sqr % 8 != 7) {
            passed_pawn_squares[WHITE][sqr] |= pawn_spans[sqr][WHITE] << 1;
            passed_pawn_squares[BLACK][sqr] |= pawn_spans[sqr][BLACK] << 1;
        }
        bishop_control_map[sqr] = (U8)pop_count(piece_attacks[BISHOP][sqr]);
    }
    // kingside first
    U64 kingside_b = 0ULL;
    set_bit(kingside_b, f7);
    set_bit(kingside_b, g7);
    set_bit(kingside_b, h7);
    set_bit(kingside_b, g6);
    set_bit(kingside_b, h6);
    pawn_shield_squares[0] = kingside_b;
    U64 queenside_b = 0ULL;
    set_bit(queenside_b, a7);
    set_bit(queenside_b, b7);
    set_bit(queenside_b, c7);
    set_bit(queenside_b, d7);
    set_bit(queenside_b, a6);
    pawn_shield_squares[1] = queenside_b;
    pawn_shield_squares[2] = flipVertical(pawn_shield_squares[0]);
    pawn_shield_squares[3] = flipVertical(pawn_shield_squares[1]);

    U64 kingside_b_region = 0ULL;
    set_bit(kingside_b_region, f8);
    set_bit(kingside_b_region, g8);
    set_bit(kingside_b_region, h8);
    set_bit(kingside_b_region, g7);
    set_bit(kingside_b_region, h7);
    castle_regions[0] = kingside_b_region;
    U64 queenside_b_region = 0ULL;
    set_bit(queenside_b_region, a8);
    set_bit(queenside_b_region, b8);
    set_bit(queenside_b_region, c8);
    set_bit(queenside_b_region, d8);
    set_bit(queenside_b_region, a7);
    castle_regions[1] = queenside_b_region;

    castle_regions[2] = flipVertical(castle_regions[0]);
    castle_regions[3] = flipVertical(castle_regions[1]);
}


static inline int DistanceToCenter(U16 king_pos) {
    int KingFile = king_pos % 8;
    int KingRank = king_pos / 8;
    int KingDistToCenterFile = MAX(3 - KingFile, KingFile - 4);
    int KingDistToCenterRank = MAX(3 - KingRank, KingRank - 4);
    int KingDistToCenter = KingDistToCenterFile + KingDistToCenterRank;
    return KingDistToCenter;
}



// we should probably give a point for pawns
const int piece_attack_strength[PIECE_COUNT] = {
    0,
    0,
    2,
    2,
    3,
    5,
    0
};

const int attack_weight[] = {
    0,
    0,
    50,
    70,
    82,
    90,
    95,
    97
};

// These should likely be interpolated later
static const int passed_bonus[3] = {
    10,     // Opening
    15,     // Middlegame
    20      // Endgame
};

static const int SafetyTable[100] = {
    0,  0,   1,   2,   3,   5,   7,   9,  12,  15,
  18,  22,  26,  30,  35,  39,  44,  50,  56,  62,
  68,  75,  82,  85,  89,  97, 105, 113, 122, 131,
 140, 150, 169, 180, 191, 202, 213, 225, 237, 248,
 260, 272, 283, 295, 307, 319, 330, 342, 354, 366,
 377, 389, 401, 412, 424, 436, 448, 459, 471, 483,
 494, 500, 500, 500, 500, 500, 500, 500, 500, 500,
 500, 500, 500, 500, 500, 500, 500, 500, 500, 500,
 500, 500, 500, 500, 500, 500, 500, 500, 500, 500,
 500, 500, 500, 500, 500, 500, 500, 500, 500, 500
};

double space_penalty_based_on_piece_count[] = {
    0,
    0.05,
    0.18,
    0.35,
    0.55,
    0.75,
    0.90,
    0.95
};


inline int FlatEvaluat3e(Position *pos) {
    int material[2] = {0};
    U64 pieces = pos->pieceBB[ANY];
    while (pieces) {
        U16 sqr = pop_lsb(&pieces);
        Color color = PositionGetColor(pos,sqr);
        PieceType pt = PositionGetPiece(pos,sqr);
        material[color] += get_piece_value(pt);
    }
    return material[pos->turn] - material[!pos->turn];
}


inline int FlatEvaluate(Position *pos) {
#ifdef PROFILE_EVAL
    clock_t start = clock();
#endif
    // draw by insufficient material
    U64 real_pieces=pos->pieceBB[ANY] ^ (pos->pieceBB[KING] | pos->pieceBB[PAWN]);
    int pieces_total = pop_count(real_pieces);
    int white_pieces_total = pop_count(real_pieces & pos->colorBB[WHITE]);
    int black_pieces_total = pop_count(real_pieces & pos->colorBB[BLACK]);
    
#ifdef DEBUG_EVAL
    double piece_evals[64]={0.0};
#endif

    int piece_attackers[2] = {0};
    int piece_defenders[2] = {0};
    int attack_values[2] = {0};
    int defend_values[2] = {0};
    int material[2] = {0};
    int opening[2] = {0};
    int endgame[2] = {0};

    int raw_material_point_count[2] = {0};
    
    // loop over all pieces
    const U64 pawns[2] = {pos->pieceBB[PAWN] & pos->colorBB[WHITE], pos->pieceBB[PAWN] & pos->colorBB[BLACK]};

    U64 pawn_control[2];
    {
        const U64 forward_w = (pawns[WHITE]) >> 8;
        const U64 forward_b = (pawns[BLACK]) << 8;
        pawn_control[WHITE] = (forward_w & not_a_file) >> 1 | (forward_w & not_h_file) << 1;
        pawn_control[BLACK] = (forward_b & not_a_file) >> 1 | (forward_b & not_h_file) << 1;
    }
    int pawn_eval[2]={0};
    const U64 control[2] = {PositionGetControlBB(pos, WHITE), PositionGetControlBB(pos, BLACK)};
    const int minor_piece_unprotected_penalty = 4;

    U64 open_files = 0ULL;
    U64 semi_open_files = 0ULL;
    int open_file_count=0;

    U64 file_bb = FileABB;
    for (int file=0; file<8; file++) {
        const U64 pawns_on_file = file_bb & pos->pieceBB[PAWN];
        // NOTE this doesnt account for doubled enemy pawns and no protectors in front of king lol
        if (pawns_on_file == 0) {
            open_files |= file_bb;
            open_file_count++;
        } else if (!more_than_one(pawns_on_file)) {
            semi_open_files |= file_bb;
        }
        if (file != 7) {
            file_bb <<= 1;
        }
    }

    // check if pawn hash table entry exists
    TTP_Entry *ttp = NULL;
    if (ttp != NULL) {
        material[WHITE] += ttp->eval;
        pawn_transpositions++;
    } else {
        int pawn_control_bonus_white = pop_count(pawn_control[WHITE]);
        int pawn_control_bonus_black = pop_count(pawn_control[BLACK]);
        opening[WHITE] += pawn_control_bonus_white;
        opening[BLACK] += pawn_control_bonus_black;

    #ifdef DEBUG_EVAL
        printf("White pawn control bonus: %d\n", pawn_control_bonus_white);
        printf("Black pawn control bonus: %d\n", pawn_control_bonus_black);
    #endif

        // backwards pawns
        const U64 wBackwards = backwards_pawns_white(pawns[WHITE], pawns[BLACK]);
        const U64 bBackwards = backwards_pawns_black(pawns[BLACK], pawns[WHITE]);
        int backwards_penalty_white = pop_count(wBackwards);
        int backwards_penalty_black = pop_count(bBackwards);
        
        opening[WHITE] -= backwards_penalty_white * 6;
        opening[BLACK] -= backwards_penalty_black * 6;

    #ifdef DEBUG_EVAL
        printf("Backwards pawn penalty white: %d\n",backwards_penalty_white);
        printf("Backwards pawn penalty black: %d\n",backwards_penalty_black);
    #endif

        const int protected_bonus_pawn = 2;
        // now evaluate them individually
        U64 pawn_iter = pos->pieceBB[PAWN];
        int passed_bonuses[2] = {0};
        while (pawn_iter) {
            U16 sqr = pop_lsb(&pawn_iter);
            Color color = PositionGetColor(pos, sqr);
            int p_eval = 0;
            opening[color] += opening_pawn_map[color][sqr];
            endgame[color] += endgame_pawn_map[color][sqr];

            // doubled pawns
            const U64 similar_pawns = pawn_spans[sqr][color] & pawns[color];
            int doubled = (int)_mm_popcnt_u64(similar_pawns);//pop_count(similar_pawns);
            opening[color] -= doubled * 6;
            endgame[color] -= doubled * 9;

            U64 lanes = neighbor_files[sqr];// fileBB(sqr % 8);
            // if (sqr % 8) lanes |= (lanes >> 1);
            // if (sqr % 8 != 7) lanes |= (lanes << 1);
            const U64 group = pawns[color] & lanes;
            // isolated pawn penalty
            if (!more_than_one(group)) {
                endgame[color] -= 20;
            } else {
                // pawn chain
                const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
                int protector_count = pop_count(protectors);
                opening[color] += protector_count * 2;
                endgame[color] += protector_count * 6;
            }

            // slight bonus for pawn being protected
            if (get_bit(control[color],sqr)) {
                opening[color] += 3;
            }

            material[color] += 93;
            if ((passed_pawn_squares[color][sqr] & pos->pieceBB[PAWN]) == 0) {
                // NOTE we're actually adding the endgame pawn map twice but that's
                // the same as effectively doubling it for passers
                endgame[color] += 35;
            }
        #ifdef DEBUG_EVAL
            piece_evals[sqr] = p_eval;
        #endif
            // pawn_eval[color] += p_eval;
        }
        // passed pawns

    #ifdef DEBUG_EVAL
        printf("White passed pawn bonus: %d\n",passed_bonuses[WHITE]);
        printf("Black passed pawn bonus: %d\n",passed_bonuses[BLACK]);
    #endif
    #ifdef DEBUG_EVAL
        printf("Pawn eval white: %d\n",pawn_eval[WHITE]);
        printf("Pawn eval black: %d\n",pawn_eval[BLACK]);
    #endif
    }
    // calculate space bonus
    U64 controlled_squares_for_minor_pieces[2] = {0ULL};
    controlled_squares_for_minor_pieces[WHITE] = minor_piece_space[WHITE] & (~pos->pieceBB[ANY]) & ~(control[BLACK]);
    controlled_squares_for_minor_pieces[BLACK] = minor_piece_space[BLACK] & (~pos->pieceBB[ANY]) & ~(control[WHITE]);
    // this shit makes NO sense lmao
    {
        for (Color color = WHITE; color <= BLACK; color++) {
            int total_pieces = color==WHITE?white_pieces_total:black_pieces_total;
            if (total_pieces-open_file_count > 0) {
                U64 rearend_pawns = (color == WHITE ? fill_north(pawns[color]) : fill_south(pawns[color]));
                int space_bonus = pop_count(controlled_squares_for_minor_pieces[color]);
                space_bonus += pop_count(rearend_pawns & controlled_squares_for_minor_pieces[color]);
                const int bonus_per_safe_square = 4;
                space_bonus *= bonus_per_safe_square;
                space_bonus = (int)((double)space_bonus * space_penalty_based_on_piece_count[total_pieces-open_file_count]);

                opening[color] += space_bonus;

            #ifdef DEBUG_EVAL
                printf("Space bonus %d: %d\n",color,space_bonus);
            #endif
            }
        }
    }

    U64 king_attack_box[2] = {king_attack_boxes[pos->king_squares[WHITE]], king_attack_boxes[pos->king_squares[BLACK]]};
#ifdef DEBUG_EVAL
    printf("King box white:");
    DebugOutputBB(king_attack_box[WHITE]);
    printf("King box black:");
    DebugOutputBB(king_attack_box[BLACK]);
#endif

    for (PieceType pt = KNIGHT; pt<=QUEEN; pt++) {
        U64 pieces = pos->pieceBB[pt];
        while (pieces) {
            U16 sqr = pop_lsb(&pieces);
            Color color = PositionGetColor(pos, sqr);

            int attack = 0;
            int defend = 0;

            // can this be fully precomputed somehow?
            // const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
            int piece_eval=get_piece_value(pt);
            raw_material_point_count[color] += piece_eval;
            material[color] += piece_eval;
            U64 pseudo;
            U64 attacks = attacks_bb(pt, sqr, pos->pieceBB[ANY]);
            int mobility;
            switch(pt) {
            case KNIGHT:
                // 16 on central squares, -8 on the wing, -16 in the corner
                opening[color] += (centralized_knight_map[sqr]-4) * 4;
                // bonus if protected by pawns
                // const int protected_bonus_knight = 5;
                // piece_eval += pop_count(protectors) * protected_bonus_knight;
                // bonus for pieces it attacks
                const int kn_attack_bonus = 4;
                opening[color] += pop_count(attacks & pos->colorBB[!color]) * kn_attack_bonus;

                int protection_penalty=0;
                // penalty for unprotected
                if (!get_bit(control[color],sqr)) {
                    protection_penalty = minor_piece_unprotected_penalty;
                    if (get_bit(color == WHITE ? black_half : white_half,sqr)) {
                        // big penalty if its in their side of the board
                        protection_penalty += 3;
                    }
                }
                // knight mobility bonus
                // +8 if it can move to all 8 squares
                // +0 if it can only move to 4
                if ((attacks & ~control[!color]) == 0) {
                    // big penalty for no moves to safe squares
                    mobility = -10;
                    if (get_bit(color == WHITE ? black_half : white_half,sqr)) {
                        // big penalty if its in their side of the board
                        if (protection_penalty) {
                            protection_penalty += 10;
                        }
                        protection_penalty += 25;
                    }
                } else {
                    const int knight_mobility_bonus = 2;
                    mobility = (pop_count(attacks & (~pos->colorBB[color]))-4) * knight_mobility_bonus;
                }

                opening[color] -= protection_penalty;
                opening[color] += mobility;
                endgame[color] += mobility;

                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);
                break;
            case BISHOP:
                // bonus for pieces it controls
                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);

                // 2 points per square they can move to (good bishop vs bad bishop)
                if ((attacks & ~control[!color]) == 0) {
                    // big penalty for no moves to safe squares
                    mobility = -8;
                    if (get_bit(color == WHITE ? black_half : white_half,sqr)) {
                        // big penalty if its in their side of the board
                        opening[color] -= 20;
                    }
                } else {
                    mobility = (pop_count(attacks)-5) * 2;
                }
                opening[color] += mobility;
                
                // bonus for pieces it attacks
                opening[color] += pop_count(attacks & pos->colorBB[!color]) * 3;

                // bonus if protected by pawn
                // const int protected_bonus_bishop = 4;
                // piece_eval += pop_count(protectors) * protected_bonus_bishop;
                opening[color] += bishop_long_diag_bonus[sqr];
                // penalty for unprotected
                if (!get_bit(control[color],sqr)) {
                    opening[color] -= minor_piece_unprotected_penalty;
                    if (get_bit(color == WHITE ? black_half : white_half,sqr)) {
                        // big penalty if its in their side of the board
                        opening[color] -= 3;
                    }
                }
                break;
            case ROOK:
                pseudo = piece_attacks[ROOK][sqr];
                // bonus for semi open file
                mobility = pop_count(attacks);
                opening[color] += (mobility-5)*2;
                endgame[color] += (mobility-8)*2;

                // doubled rook bonus
                // this bonus is added to both rooks
                const int doubled_count = pop_count(fileBB(sqr%8) & attacks & pos->pieceBB[ROOK] & pos->colorBB[color]);
                const int rook_stack_bonus = 4;
                int doubled_bonus = doubled_count * rook_stack_bonus;
                opening[color] += doubled_bonus;

                const int connected = pop_count(rankBB(sqr / 8) & attacks & pos->pieceBB[ROOK] & pos->colorBB[color]);
                const int rook_connected_bonus = 3;
                int connected_bonus = connected * rook_connected_bonus;
                opening[color] += connected_bonus;

                int file_bonus=0;
                const U64 blocking_pawns = pawn_spans[sqr][color] & pos->pieceBB[PAWN];
                if (blocking_pawns == 0) {
                    file_bonus = 8;
                // this poorly written if statement is so the rook gets a bonus for being on a file with doubled pawns
                } else if (blocking_pawns == 1 || !(blocking_pawns & pawns[color])) {
                    if (blocking_pawns & pawns[color]) {
                        file_bonus = 4;
                    } else {
                        file_bonus = 6;
                    }
                }
                opening[color] += file_bonus;

                // bonus for pieces it x rays (and attacks)
                int xray_bonus = pop_count(pseudo & pos->colorBB[!color]);
                int attack_bonus = pop_count(attacks & pos->colorBB[!color]) * 2;
                opening[color] += attack_bonus + xray_bonus;
                endgame[color] += attack_bonus;

                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);

                // rook on 7th
                const int rook_on_7th_bonus = 7;
                if (square_bb(sqr) & (color == WHITE ? Rank7BB : Rank2BB)) {
                    opening[color] += rook_on_7th_bonus * 2;
                    endgame[color] += rook_on_7th_bonus;
                }
                break;
            case QUEEN:
                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);
                mobility = pop_count(attacks);
                opening[color] += (mobility - 5);
                endgame[color] += (mobility - 12)*2;
                break;
            default:
                break;
            }
            if (attack != 0) {
                piece_attackers[color] += 1;
                attack_values[color] += piece_attack_strength[pt]*attack;
            } if (defend != 0) {
                piece_defenders[color] += 1;
                defend_values[color] += piece_attack_strength[pt]*defend;
            }
            
        #ifdef DEBUG_EVAL
            piece_evals[sqr] = piece_eval;
        #endif
            // material[color] += piece_eval;
        }
    }
#ifdef DEBUG_EVAL
    printf("\n");
    for (U16 sqr=a8; sqr<=h1; sqr++) {
        printf("%3.f ", piece_evals[sqr]);
        if (sqr%8==7) {
            printf("\n");
        }
    }
    printf("\n");
    printf("Bonuses:\n");
#endif


    // point desparity is greater in endgame
    
    
    // bishop pair
    // const int bishop_pair_bonus = gamestate == ENDGAME ? 32 : 26;
    if (pos->piece_count[BISHOP + WHITE*7] == 2) {
        endgame[WHITE] += 33;
        opening[WHITE] += 8;
    #ifdef DEBUG_EVAL
        printf("White bishop pair bonus\n");
    #endif

    } if (pos->piece_count[BISHOP + BLACK*7] == 2) {
        endgame[BLACK] += 33;
        opening[BLACK] += 8;
    #ifdef DEBUG_EVAL
        printf("Black bishop pair bonus\n");
    #endif
    }

    // knight outposts
    const int knight_outpost_bonus = 10;
    const int bishop_outpost_bonus = 6;
    U64 outposts[2];
    // TODO: this is NOT what an outpost is!!! An outpost must be a square that a pawn can't jump forward and attack!
    // It's not necessarily a square that's simply not attacked by a pawn!
    for (Color color=WHITE; color<=BLACK; color++) {
        outposts[color] = minor_piece_space[!color] & (pawn_control[color] & (color == WHITE ? black_half : white_half));
        outposts[color] = outposts[color] & (~(color == WHITE ? fill_south(pawn_control[BLACK]) : fill_north(pawn_control[WHITE])));
        // printf("outposts for %d\n",color);
        // DebugOutputBB(outposts[color]);
        int outpost_bonus = pop_count(outposts[color] & pos->pieceBB[KNIGHT] & pos->colorBB[color]) * knight_outpost_bonus;
        outpost_bonus += pop_count(outposts[color] & pos->pieceBB[BISHOP] & pos->colorBB[color]) * bishop_outpost_bonus;
        opening[color] += outpost_bonus*2;
        endgame[color] += outpost_bonus;
    #ifdef DEBUG_EVAL
        printf("Outpost bonus for %d: %d\n",color,outpost_bonus);
    #endif
    }

    // // king safety
    {
        int castling_bonus_white = 0;
        int castling_bonus_black = 0;
        if (pos->st->castled & BLACK_CASTLED) {
            // castling_bonus_black += 10;
        } else {
            if (pos->st->castling_rights == 0) {
                castling_bonus_black -= 15;
            } else if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) == 0 || (pos->st->castling_rights & BLACK_CASTLE_QUEENSIDE) == 0) {
                castling_bonus_black -= 6;
            }
        }

        if (pos->st->castled & WHITE_CASTLED) {
            // castling_bonus_white += 10;
        } else {
            if (pos->st->castling_rights == 0) {
                castling_bonus_white -= 15;
            } else if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) == 0 || (pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) == 0) {
                castling_bonus_white -= 6;
            }
        }

        {
            const int king_semiopen_penalty = 15;
            const int king_open_penalty = 18;
            const int king_semiopen_near_penalty = 11;
            const int king_open_near_penalty = 14;

            for (Color color=WHITE; color<=BLACK; color++) {
                int safety_penalty=0;
                // king on semi open or open file, or semi open or open file next to king
                if (square_bb(pos->king_squares[color]) & open_files) {
                    safety_penalty += king_open_penalty;
                } else if (square_bb(pos->king_squares[color]) & semi_open_files) {
                    safety_penalty += king_semiopen_penalty;
                }
                    // squares next to king
                if (pos->king_squares[color]%8 != 0) {
                    U16 left_sqr = pos->king_squares[color]-1;
                    if (get_bit(open_files, left_sqr)) {
                        safety_penalty += king_open_near_penalty;
                    } else if (get_bit(semi_open_files, left_sqr)) {
                        safety_penalty += king_semiopen_near_penalty;
                    }
                } if (pos->king_squares[color]%8 != 7) {
                    U16 right_sqr = pos->king_squares[color]+1;
                    if (get_bit(open_files, right_sqr)) {
                        safety_penalty += king_open_near_penalty;
                    } else if (get_bit(semi_open_files, right_sqr)) {
                        safety_penalty += king_semiopen_near_penalty;
                    }
                }
                opening[color] -= safety_penalty;
            }
        }
        // // pawn shield
        const int pawn_shield_penalty = 10;
        U64 king_bb_w = square_bb(pos->king_squares[WHITE]);
        U64 king_bb_b = square_bb(pos->king_squares[BLACK]);
        if (castle_regions[0] & king_bb_b) {
            // kingside pawns in front of black
            castling_bonus_black -= (3 - pop_count(pawns[BLACK] & pawn_shield_squares[0])) * pawn_shield_penalty;
        } else if (castle_regions[1] & king_bb_b) {
            // queenside pawns in front of black
            castling_bonus_black -= (3 - pop_count(pawns[BLACK] & pawn_shield_squares[1])) * pawn_shield_penalty;
        }
        if (castle_regions[2] & king_bb_w) {
            // kingside pawns in front of white
            castling_bonus_white -= (3 - pop_count(pawns[WHITE] & pawn_shield_squares[2])) * pawn_shield_penalty;
        } else if (castle_regions[3] & king_bb_w) {
            // queenside pawns in front of white
            castling_bonus_white -= (3 - pop_count(pawns[WHITE] & pawn_shield_squares[3])) * pawn_shield_penalty;
        }
    #ifdef DEBUG_EVAL
        printf("Castling bonus white: %d\n",castling_bonus_white);
        printf("Castling bonus black: %d\n",castling_bonus_black);
    #endif
        opening[WHITE] += castling_bonus_white;
        opening[BLACK] += castling_bonus_black;
        // printf("Castling bonus white: %d\n",castling_bonus_white);
        // printf("Castling bonus black: %d\n",castling_bonus_black);
    }

    {
        for (Color color=WHITE;color<=BLACK;color++) {
            // active king in endgame
            const int active_king_endgame_bonus = 9;
            endgame[color] += centralized_knight_map[pos->king_squares[color]] * active_king_endgame_bonus;
            // king attacking pawns
            // ought to refactor this to just general "is piece protected?" bonus
            const int king_attacking_pawns_bonus = 13;
            const U64 king_attacks = piece_attacks[KING][pos->king_squares[color]];
            endgame[color] += pop_count(king_attacks & pawns[!color]) * king_attacking_pawns_bonus;
            // king defending pawns
            const int king_defending_pawns_bonus = 8;
            endgame[color] += pop_count(king_attacks & pawns[color]) * king_defending_pawns_bonus;
        }
    }

    int white_king_attack_score = (int)((double)(attack_values[WHITE] * attack_weight[piece_attackers[WHITE]]) / 100.0);
    int black_king_attack_score = (int)((double)(attack_values[BLACK] * attack_weight[piece_attackers[BLACK]]) / 100.0);

    // NOTE: dividing by more than 100 since defence is harder than offense!!
    int attack_bonus_white = MAX(0,white_king_attack_score);
    int attack_bonus_black = MAX(0,black_king_attack_score);
    opening[WHITE] += attack_bonus_white*5;
    opening[BLACK] += attack_bonus_black*5;
    endgame[WHITE] += attack_bonus_white;
    endgame[BLACK] += attack_bonus_black;

#ifdef DEBUG_EVAL
    printf("White attack on black king score: %d\n",attack_bonus_white);
    printf("Black attack on white king score: %d\n",attack_bonus_black);
#endif
    evaluated_positions++;
    // Defenders and attackers near king
#ifdef PROFILE_EVAL
    clock_t end = clock();
    double time_this_iter = ((double) (end - start)) / CLOCKS_PER_SEC;
    printf("Evaluated position in %f\n",time_this_iter);
#endif
    
    // this is how much each piece contributes to the current phase of the game
    int pawnPhase = 0;
    int bishopPhase = 1;
    int knightPhase = 1;
    int rookPhase = 2;
    int queenPhase = 4;
    int totalPhase = pawnPhase * 16 + knightPhase * 4 + bishopPhase * 4 + rookPhase * 4 + queenPhase * 2;

    int phase = totalPhase;
    phase -= (pos->piece_count[KNIGHT + WHITE*7] + pos->piece_count[KNIGHT + BLACK*7]) * knightPhase;
    phase -= (pos->piece_count[BISHOP + WHITE*7] + pos->piece_count[BISHOP + BLACK*7]) * bishopPhase;
    phase -= (pos->piece_count[ROOK + WHITE*7] + pos->piece_count[ROOK + BLACK*7]) * rookPhase;
    phase -= (pos->piece_count[QUEEN + WHITE*7] + pos->piece_count[QUEEN + BLACK*7]) * queenPhase;
    phase = (phase * 256 + (totalPhase / 2)) / totalPhase;
    // printf("%d\n",phase);
    int general_eval = (material[WHITE]) - (material[BLACK]);
    int opening_eval = opening[WHITE] - opening[BLACK];
    int endgame_eval = endgame[WHITE] - endgame[BLACK];

    int positional_interp = ((opening_eval * (256-phase)) + (endgame_eval * phase)) / 256;
    int eval = general_eval + positional_interp;
    // printf ("Opening eval: %d\n",opening_eval);
    // printf ("Endgame eval: %d\n",endgame_eval);
    // printf ("Interp eval: %d\n",positional_interp);
    
    return pos->turn == WHITE ? eval : -eval;
}
