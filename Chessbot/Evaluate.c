#include "Evaluate.h"
#include "Position.h"
#include <stdlib.h>
#include <stdio.h>
#include "Types.h"
#include "Magic.h"
#include <assert.h>
#include "Transposition.h"


int evaluated_positions=0;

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

static U8 bishop_control_map[64];

static int bishop_long_diag_bonus[64] = {
    0,0,0,0,0,0,0,0,
    0,2,0,0,0,0,2,0,
    0,0,2,0,0,2,0,0,
    0,0,0,2,2,0,0,0,
    0,0,0,2,2,0,0,0,
    0,0,2,0,0,2,0,0,
    0,2,0,0,0,0,2,0,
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
// flip indices - so we don't have to recalculate things
static int flip[2][64] = { {
    56, 57, 58, 59, 60, 61, 62, 63,
    48, 49, 50, 51, 52, 53, 54, 55,
    40, 41, 42, 43, 44, 45, 46, 47,
    32, 33, 34, 35, 36, 37, 38, 39,
    24, 25, 26, 27, 28, 29, 30, 31,
    16, 17, 18, 19, 20, 21, 22, 23,
    8, 9, 10, 11, 12, 13, 14, 15,
    0, 1, 2, 3, 4, 5, 6, 7
    },
    {0}
};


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
    const int opening_pawn_bonus = 2;
    const int endgame_pawn_bonus = 5;

    for (int sqr=0; sqr<64; sqr++) {
        flip[BLACK][sqr] = sqr;
    }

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
    // for (int sqr=a8; sqr<=h1; sqr++) {
    //  opening_pawn_map[WHITE][sqr] = opening_pawn_map[BLACK][flip[WHITE][sqr]];
    //  endgame_pawn_map[WHITE][sqr] = endgame_pawn_map[BLACK][flip[WHITE][sqr]];
    // }
    // for (int sqr=a8; sqr)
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


static inline int get_attack_surplus_bonus(int surplus) {
    if (surplus > 0) {
        if (surplus == 1) {
            return 15;
        } else if (surplus == 2) {
            return 75;
        } else if (surplus == 3) {
            return 150;
        } else {
            return 250;
        }
    }
    return 0;
}


// we should probably give a point for pawns
const int piece_attack_strength[PIECE_COUNT] = {
    0,
    0,
    20,
    20,
    40,
    80,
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
    25      // Endgame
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



inline int FlatEvaluate(Position *pos) {
    // draw by insufficient material
    U64 real_pieces=pos->pieceBB[ANY] ^ (pos->pieceBB[KING] | pos->pieceBB[PAWN]);
    int pieces_total = pop_count(real_pieces);
    int white_pieces_total = pop_count(real_pieces & pos->colorBB[WHITE]);
    int black_pieces_total = pop_count(real_pieces & pos->colorBB[BLACK]);
    // determine phase of the game
    const int gamestate = pieces_total <= 7 ? ENDGAME : pieces_total <= 10 ? MIDDLEGAME : OPENING;
    // if (gamestate == ENDGAME && pos->pieceBB[PAWN]==0ULL) {
    //  // insufficient material
    //  if (pieces_total == 0) {
    //      return 0;
    //  }
    //  // insufficient material
    //  if (pieces_total == 1 && (pos->pieceBB[KNIGHT] || pos->pieceBB[BISHOP])) {
    //      return 0;
    //  }
    //  // insufficient material
    //  if (pieces_total == 2 && (!pos->pieceBB[QUEEN] && !pos->pieceBB[KING])) {
    //      return 0;
    //  }
    // }
#ifdef DEBUG
    double piece_evals[64]={0.0};
#endif

    int piece_attackers[2] = {0};
    int piece_defenders[2] = {0};
    int attack_values[2] = {0};
    int defend_values[2] = {0};
    int material[2] = {0};

    int raw_pawn_point_count[2] = {0};
    int raw_material_point_count[2] = {0};

    //pure materialistic evaluation
    
    // for (int color = 0; color < 2; color++) {
    //  U64 pieces = pos->colorBB[color];
    //  U64 pawns = pos->pieceBB[PAWN] & pieces;
    //  while (pieces) {
    //      U16 sqr = pop_lsb(&pieces);
    //      PieceType pt = PositionGetPiece(pos, sqr);
    //      material[color] += get_piece_value(pt);
    //  }
    //  while (pawns) {
    //      U16 sqr = pop_lsb(&pawns);
    //      material[color] += opening_pawn_map[color][sqr];
    //  }
    // }
    // if (pos->turn == WHITE) {
    //  return material[0] - material[1];
    // } else {
    //  return material[1] - material[0];
    // }

    // FIX SEARCH EXPLOSION!!
    // loop over all pieces
    const U64 pawns[2] = {pos->pieceBB[PAWN] & pos->colorBB[WHITE], pos->pieceBB[PAWN] & pos->colorBB[BLACK]};

    U64 pawn_control[2];
    {
        const U64 forward_w = (pawns[WHITE]) >> 8;
        const U64 forward_b = (pawns[BLACK]) << 8;
        pawn_control[WHITE] = (forward_w & not_a_file) >> 1 |  (forward_w & not_h_file) << 1;
        pawn_control[BLACK] = (forward_b & not_a_file) >> 1 |  (forward_b & not_h_file) << 1;
    }
    const U64 control[2] = {PositionGetControlBB(pos, WHITE), PositionGetControlBB(pos, BLACK)};
    const int minor_piece_unprotected_penalty = 4;
    int pawn_control_bonus_white = pop_count(pawn_control[WHITE]) * 2;
    int pawn_control_bonus_black = pop_count(pawn_control[BLACK]) * 2;
    material[WHITE] += pawn_control_bonus_white;
    material[BLACK] += pawn_control_bonus_black;
#ifdef DEBUG
    printf("White pawn control bonus: %d\n", pawn_control_bonus_white);
    printf("Black pawn control bonus: %d\n", pawn_control_bonus_black);
#endif
    
    U64 open_files = 0ULL;
    U64 semi_open_files = 0ULL;
    int open_file_count=0;
    for (int file=0; file<8; file++) {
        const U64 pawns_on_file = fileBB(file) & pos->pieceBB[PAWN];
        // NOTE this doesnt account for doubled enemy pawns and no protectors in front of king lol
        if (pawns_on_file == 0) {
            open_files |= fileBB(file);
            open_file_count++;
        } else if (!more_than_one(pawns_on_file)) {
            semi_open_files |= fileBB(file);
        }
    }

    // U64 white_attackers = 0ULL;
    // U64 black_attackers = 0ULL;

    // check if pawn hash table entry exists
    TTP_Entry *ttp = NULL;//TTP_GetEntry(pos->st->hash_pawns);
    if (ttp) {
        material[WHITE] += ttp->eval;
    } else {
        int pawn_eval[2]={0};
        // backwards pawns
        const int backwards_penalty = 9;
        const U64 wBackwards = backwards_pawns_white(pawns[WHITE], pawns[BLACK]);
        const U64 bBackwards = backwards_pawns_black(pawns[BLACK], pawns[WHITE]);
        int backwards_penalty_white = pop_count(wBackwards) * backwards_penalty;
        int backwards_penalty_black = pop_count(bBackwards) * backwards_penalty;
        pawn_eval[WHITE] -= backwards_penalty_white;
        pawn_eval[BLACK] -= backwards_penalty_black;
    #ifdef DEBUG
        printf("Backwards pawn penalty white: %d\n",backwards_penalty_white);
        printf("Backwards pawn penalty black: %d\n",backwards_penalty_black);
    #endif

        const int doubled_penalty=10;
        const int protected_bonus_pawn = 4;
        // now evaluate them individually
        U64 pawn_iter = pos->pieceBB[PAWN];
        while (pawn_iter) {
            U16 sqr = pop_lsb(&pawn_iter);
            Color color = PositionGetColor(pos, sqr);
            int p_eval = 0;
            p_eval += gamestate == ENDGAME ? endgame_pawn_map[color][sqr] : opening_pawn_map[color][sqr];
            // doubled pawns
            const U64 similar_pawns = pawn_spans[sqr][color] & pawns[color];
            p_eval -= pop_count(similar_pawns) * doubled_penalty;
            // pawn chain
            const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
            p_eval += pop_count(protectors) * protected_bonus_pawn;
            p_eval += 92;
            #ifdef DEBUG
            piece_evals[sqr] = p_eval;
            #endif
            pawn_eval[color] += p_eval;
        }
        // pawn_eval[WHITE] += pop_count(pawn_control[WHITE]) * pawn_space_bonus;
        // pawn_eval[WHITE] += pop_count(pawn_control[BLACK]) * pawn_space_bonus;
        // store in tt
        //TTP_SetEntry(pos->st->hash_pawns, pawn_eval[WHITE]-pawn_eval[BLACK]);
        material[WHITE] += pawn_eval[WHITE];
        material[BLACK] += pawn_eval[BLACK];
        // printf("Pawn eval white: %d\n",pawn_eval[WHITE]);
        // printf("Pawn eval black: %d\n",pawn_eval[BLACK]);
    }
    // calculate space bonus
    U64 controlled_squares_for_minor_pieces[2] = {0ULL};
    for (Color color=WHITE;color<=BLACK;color++) {
        controlled_squares_for_minor_pieces[color] = (minor_piece_space[color] & (~pos->pieceBB[ANY])) & ~(control[!color]);
    }
    // this shit makes NO sense lmao
    if (gamestate != ENDGAME) {
        const double space_bonus = 3.0;
        if (white_pieces_total - open_files > 0) {
            int space_bonus_white = pop_count(controlled_squares_for_minor_pieces[WHITE]);
            // count rearend pawn space a second time to double it
            U64 white_rearend_pawns = (pawns[WHITE]) << 8;
            space_bonus_white += pop_count(white_rearend_pawns & controlled_squares_for_minor_pieces[WHITE]);
            space_bonus_white = (int)((double)space_bonus_white * space_penalty_based_on_piece_count[white_pieces_total-open_file_count] * space_bonus);

            material[WHITE] += space_bonus_white;
        #ifdef DEBUG
            printf("Space bonus white: %d\n",space_bonus_white);
        #endif
            // DebugOutputBB(controlled_squares_for_minor_pieces[WHITE]);
            // DebugOutputBB(minor_piece_space[WHITE]);
            // DebugOutputBB(control[WHITE]);
            // printf("Space bonus white: %d\n", space_bonus_white);
        }
        if (black_pieces_total - open_files > 0) {
            int space_bonus_black = pop_count(controlled_squares_for_minor_pieces[BLACK]);
            U64 black_rearend_pawns = (pawns[BLACK]) >> 8;
            space_bonus_black += pop_count(black_rearend_pawns & controlled_squares_for_minor_pieces[BLACK]);

            space_bonus_black = (int)((double)space_bonus_black * space_penalty_based_on_piece_count[black_pieces_total-open_file_count] * space_bonus);

            material[BLACK] += space_bonus_black;
        #ifdef DEBUG
            printf("Space bonus black: %d\n",space_bonus_black);
        #endif
            // DebugOutputBB(controlled_squares_for_minor_pieces[BLACK]);
            // DebugOutputBB(minor_piece_space[BLACK]);
            // DebugOutputBB(control[BLACK]);
            // printf("Space bonus black: %d\n", space_bonus_black);
        }

    }
    // passed pawns
    U64 pawn_iter = pos->pieceBB[PAWN];
    int passed_bonuses[2] = {0};
    while (pawn_iter) {
        U16 sqr = pop_lsb(&pawn_iter);
        Color color = PositionGetColor(pos, sqr);
        if ((passed_pawn_squares[color][sqr] & pos->pieceBB[PAWN]) == 0) {
            int bonus;
            bonus = passed_bonus[gamestate];
            bonus += endgame_pawn_map[color][sqr] * gamestate == ENDGAME ? 3 : 2;
            passed_bonuses[color] += bonus;
        }
        raw_pawn_point_count[color]++;
    }
#ifdef DEBUG
    printf("White passed pawn bonus: %d\n",passed_bonuses[WHITE]);
    printf("Black passed pawn bonus: %d\n",passed_bonuses[BLACK]);
#endif
    material[WHITE] += passed_bonuses[WHITE];
    material[BLACK] += passed_bonuses[BLACK];

    U64 king_attack_box[2] = {king_attack_boxes[pos->king_squares[WHITE]], king_attack_boxes[pos->king_squares[BLACK]]};

    for (PieceType pt = KNIGHT; pt<=QUEEN; pt++) {
        U64 pieces = pos->pieceBB[pt];
        while (pieces) {
            U16 sqr = pop_lsb(&pieces);
            Color color = PositionGetColor(pos, sqr);

            int attack = 0; //in_attack_range[pos->king_squares[!color]][sqr];
            int defend = 0;
            // int defend = in_attack_range[pos->king_squares[color]][sqr];
            // piece_attackers[color] += attack;
            // piece_defenders[color] += defend;
            // attack_values[color] += attack * piece_attack_strength[pt];
            // defend_values[color] += defend * piece_attack_strength[pt];
  
            // can this be fully precomputed somehow?
            const U64 protectors=PawnControlBB[color][sqr] & pawns[color];
            int piece_eval=get_piece_value(pt);
            raw_material_point_count[color] += piece_eval;
            U64 pseudo;
            U64 attacks;
            switch(pt) {
            case KNIGHT:
                // knights make back their eval thru lots of things
                piece_eval -= 20;
                piece_eval += (centralized_knight_map[sqr]-2) * 4;
                // // bonus if protected by pawns
                const int protected_bonus_knight = 4;
                piece_eval += pop_count(protectors) * protected_bonus_knight;
                // // // bonus for pieces it attacks
                const int attack_bonus = 4;
                attacks = piece_attacks[KNIGHT][sqr];
                piece_eval += pop_count(attacks & pos->colorBB[!color]) * attack_bonus;
                // knight mobility bonus
                const int knight_mobility_bonus = 2;
                piece_eval += (pop_count(attacks & ~pos->pieceBB[ANY])-3) * knight_mobility_bonus;
                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);
                // penalty for unprotected
                // this code just dont work lol control isnt in sync
                // outpost bonus
                break;
            case BISHOP:
                pseudo = piece_attacks[BISHOP][sqr];
                // bonus for pieces it controls
                attacks = attacks_bb(BISHOP, sqr, pos->pieceBB[ANY]);
                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);

                // 2 points per square they can move to (good bishop vs bad bishop)
                const int bishop_mobility_bonus = 5;
                // remember, mobility bonus implicitly includes how many squares youre attacking!!
                int mobility;
                // penalty for no movement
                const int no_moves_penalty = bishop_mobility_bonus * 4;
                if (!attacks) {
                    mobility = no_moves_penalty;
                } else {
                    mobility = (pop_count(attacks)-3) * bishop_mobility_bonus;
                }
                piece_eval += mobility;
                
                // bonus for pieces it xrays
                // piece_eval += pop_count(pseudo & pos->colorBB[!color]) * 2;
                // bonus for pieces it attacks
                piece_eval += pop_count(attacks & pos->colorBB[!color]) * 5;

                // bonus if protected by pawn
                const int protected_bonus_bishop = 6;
                piece_eval += pop_count(protectors) * protected_bonus_bishop;
                piece_eval += bishop_long_diag_bonus[sqr]*4;
                // penalty for unprotected
                break;
            case ROOK:
                // bonus for semi open file
                const U64 blocking_pawns = pawn_spans[sqr][color] & pos->pieceBB[PAWN];
                attacks = attacks_bb(ROOK, sqr, pos->pieceBB[ANY]);
                const int mobility_bonus = 2;
                piece_eval += (pop_count(attacks)-3) * mobility_bonus;
                if (!more_than_one(blocking_pawns)) {
                    // NOTE: This will lead to funny scenarios where it puts rooks on either sides of a pawn. lol.
                    // doubled rook bonus
                    const int doubled_count = pop_count(fileBB(sqr%8) & attacks & pos->pieceBB[ROOK] & pos->colorBB[color]);
                    const int rook_stack_bonus = 8;
                    piece_eval += doubled_count * rook_stack_bonus;
                    if (blocking_pawns == 0) {
                        piece_eval += 19;
                    } else {
                        if (blocking_pawns & pawns[color]) {
                            piece_eval += 11;
                        } else {
                            piece_eval += 15;
                        }
                    }
                }
                // bonus for pieces it x rays (and attacks)
                pseudo = piece_attacks[ROOK][sqr];
                piece_eval += pop_count(pseudo & pos->colorBB[!color]) * 2;
                attack = pop_count(attacks & king_attack_box[!color]);

                // bonus for pieces it attacks
                const int rook_attack_bonus = 4;
                piece_eval += pop_count(attacks & pos->colorBB[!color]) * rook_attack_bonus;
                // rook on 7th
                const int rook_on_7th_bonus = 15;
                if (square_bb(sqr) & (color == WHITE ? Rank7BB : Rank2BB)) {
                    piece_eval += rook_on_7th_bonus;
                }
                break;
            case QUEEN:
                attacks = attacks_bb(QUEEN, sqr, pos->pieceBB[ANY]);
                attack = pop_count(attacks & king_attack_box[!color]);
                defend = pop_count(attacks & king_attack_box[color]);
                // if (gamestate != OPENING) {
                const int queen_mobility_bonus = 1;
                piece_eval += (pop_count(attacks)-5) * queen_mobility_bonus;
                //  const int queen_attack_bonus = 2;
                //  piece_eval += (pop_count(attacks & pos->colorBB[!color])-2) * queen_attack_bonus;
                // }
                break;
            default:
                break;
            }
            if (attack != 0) {
                // if (color == WHITE) {
                //  set_bit(white_attackers,sqr);
                // } else {
                //  set_bit(black_attackers,sqr);
                // }
                piece_attackers[color] += 1;
                attack_values[color] += piece_attack_strength[pt]*attack;
            } if (defend != 0) {
                piece_defenders[color] += 1;
                defend_values[color] += piece_attack_strength[pt]*defend;
            }
            
            #ifdef DEBUG
            piece_evals[sqr] = piece_eval;
            #endif
            material[color] += piece_eval;
        }
    }
#ifdef DEBUG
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
    
    if (gamestate == ENDGAME) {
        int white_material_surplus = raw_material_point_count[WHITE] - raw_material_point_count[BLACK];
        int white_pawn_surplus = raw_pawn_point_count[WHITE] - raw_pawn_point_count[BLACK];
    
        // 35 as in, give a 35% bonus for each point of material in endgame
        material[WHITE] += (int)((double)white_material_surplus * 0.22);
        material[WHITE] += (int)((double)white_pawn_surplus * 0.05);
    #ifdef DEBUG
        printf("Endgame point desparity bonus: %d\n", white_material_surplus);
        printf("Endgame pawn desparity bonus: %d\n", white_pawn_surplus);
    #endif
        // double material_ratio = (double)raw_material_point_count[WHITE] / (double)raw_material_point_count[BLACK];
        //material[WHITE] += (int)MAX(0,0.75 * (double)(raw_material_point_count[WHITE] - raw_material_point_count[BLACK]) * ((double)raw_material_point_count[WHITE]/(double)raw_material_point_count[BLACK] - 1.0));
        //material[BLACK] += (int)MAX(0,0.75 * (double)(raw_material_point_count[BLACK] - raw_material_point_count[WHITE]) * ((double)raw_material_point_count[BLACK]/(double)raw_material_point_count[WHITE] - 1.0));
    }
    


    // bishop pair
    const int bishop_pair_bonus = gamestate == ENDGAME ? 45 : 32;
    if (pos->piece_count[BISHOP + WHITE*7] == 2) {
        material[WHITE] += bishop_pair_bonus;
    #ifdef DEBUG
        printf("White bishop pair bonus: %d\n",bishop_pair_bonus);
    #endif
        //printf("Bishop pair for white\n");

    } if (pos->piece_count[BISHOP + BLACK*7] == 2) {
        material[BLACK] += bishop_pair_bonus;
    #ifdef DEBUG
        printf("Black bishop pair bonus: %d\n",bishop_pair_bonus);
    #endif
        //printf("Bishop pair for black\n");
    }

    // knight outposts
    const int outpost_bonus = 10;
    U64 outposts[2];
    outposts[WHITE] = (pawn_control[WHITE] & black_half) & ~pawn_control[BLACK];
    outposts[BLACK] = (pawn_control[BLACK] & white_half) & ~pawn_control[WHITE];
    int outpost_bonus_white = pop_count(outposts[WHITE] & pos->pieceBB[KNIGHT] & pos->colorBB[WHITE]) * outpost_bonus;
    int outpost_bonus_black = pop_count(outposts[BLACK] & pos->pieceBB[KNIGHT] & pos->colorBB[BLACK]) * outpost_bonus;
    material[WHITE] += outpost_bonus_white;
    material[BLACK] += outpost_bonus_black;
#ifdef DEBUG
    printf("Outpost bonus white: %d\n",outpost_bonus_white);
    printf("Outpost bonus black: %d\n",outpost_bonus_black);
#endif
    // minor piece undefended penalty
    int undefended_penalty_white = (pop_count((~control[WHITE]) & ((pos->pieceBB[KNIGHT] | pos->pieceBB[BISHOP]) & pos->colorBB[WHITE]))) * minor_piece_unprotected_penalty;
    int undefended_penalty_black = (pop_count((~control[BLACK]) & ((pos->pieceBB[KNIGHT] | pos->pieceBB[BISHOP]) & pos->colorBB[BLACK]))) * minor_piece_unprotected_penalty;
    material[WHITE] -= undefended_penalty_white;
    material[BLACK] -= undefended_penalty_black;
#ifdef DEBUG
    printf("Undefended minor piece penalty for white: %d\n",undefended_penalty_white);
    printf("Undefended minor piece penalty for black: %d\n",undefended_penalty_black);
#endif

    int safety_penalty[2] = {0};
    // // king safety
    if (gamestate == OPENING) {
        int castling_bonus_white = 0;
        int castling_bonus_black = 0;
        if (pos->st->castled & BLACK_CASTLED) {
            castling_bonus_black += 28;
        } else {
            if ((pos->st->castling_rights & BLACK_CASTLE_KINGSIDE) == 0) {
                castling_bonus_black -= 15;
            } if ((pos->st->castling_rights & BLACK_CASTLE_QUEENSIDE) == 0) {
                castling_bonus_black -= 15;
            }
        }

        if (pos->st->castled & WHITE_CASTLED) {
            castling_bonus_white += 28;
        } else {
            if ((pos->st->castling_rights & WHITE_CASTLE_KINGSIDE) == 0){
                castling_bonus_white -= 15;
            } if ((pos->st->castling_rights & WHITE_CASTLE_QUEENSIDE) == 0) {
                castling_bonus_white -= 15;
            }
        }

        // const int king_semiopen_penalty = 15;
        // const int king_open_penalty = 18;
        // const int king_semiopen_near_penalty = 11;
        // const int king_open_near_penalty = 14;

        // for (Color color=WHITE; color<=BLACK; color++) {
        //  // king on semi open or open file, or semi open or open file next to king
        //  if (square_bb(pos->king_squares[color]) & open_files) {
        //      safety_penalty[color] += king_open_penalty;
        //  } else if (square_bb(pos->king_squares[color]) & semi_open_files) {
        //      safety_penalty[color] += king_semiopen_penalty;
        //  }
            // squares next to king
            // if (pos->king_squares[color]%8 != 0) {
            //  U16 left_sqr = pos->king_squares[color]-1;
            //  if (get_bit(open_files, left_sqr)) {
            //      safety_penalty[color] += king_open_near_penalty;
            //  } else if (get_bit(semi_open_files, left_sqr)) {
            //      safety_penalty[color] += king_semiopen_near_penalty;
            //  }
            // } if (pos->king_squares[color]%8 != 7) {
            //  U16 right_sqr = pos->king_squares[color]+1;
            //  if (get_bit(open_files, right_sqr)) {
            //      safety_penalty[color] += king_open_near_penalty;
            //  } else if (get_bit(semi_open_files, right_sqr)) {
            //      safety_penalty[color] += king_semiopen_near_penalty;
            //  }
            // }
        // }
        // // pawn shield
        const int pawn_shield_penalty = 32;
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
    #ifdef DEBUG
        printf("Castling bonus white: %d\n",castling_bonus_white);
        printf("Castling bonus black: %d\n",castling_bonus_black);
    #endif
        material[WHITE] += castling_bonus_white;
        material[BLACK] += castling_bonus_black;
        // printf("Castling bonus white: %d\n",castling_bonus_white);
        // printf("Castling bonus black: %d\n",castling_bonus_black);
    // flip
    // for (int sqr=a8; sqr<=h1; sqr++) {
    //  pawn_maps[OPENING][WHITE][sqr] = pawn_maps[OPENING][BLACK][63 - (sqr)];
    //  pawn_maps[MIDDLEGAME][WHITE][sqr] = pawn_maps[MIDDLEGAME][BLACK][63 - (sqr)];
    //  pawn_maps[ENDGAME][WHITE][sqr] = pawn_maps[ENDGAME][BLACK][63 - (sqr)];

    // }
    // DebugOutputBB(pawn_maps[ENDGAME][WHITE]);
    // printf("\n");
    // for (int sqr=a8; sqr<=h1; sqr++) {
    //  printf("%d", pawn_maps[ENDGAME][BLACK][sqr]);
    //  if (sqr%8==7) {
    //      printf("\n");
    //  }
    // }
    // printf("\n");
    }

    if (gamestate == ENDGAME) {
        // active king in endgame
        const int active_king_endgame_bonus = 10;
        material[WHITE] += centralized_knight_map[pos->king_squares[WHITE]] * active_king_endgame_bonus;
        material[BLACK] += centralized_knight_map[pos->king_squares[BLACK]] * active_king_endgame_bonus;
        // king attacking pawns
        // ought to refactor this to just general "is piece protected?" bonus
        const int king_attacking_pawns_bonus = 16;
        const U64 king_attacks_white = piece_attacks[KING][pos->king_squares[WHITE]];
        const U64 king_attacks_black = piece_attacks[KING][pos->king_squares[BLACK]];
        material[WHITE] += pop_count(king_attacks_white & pawns[BLACK]) * king_attacking_pawns_bonus;
        material[BLACK] += pop_count(king_attacks_black & pawns[WHITE]) * king_attacking_pawns_bonus;
        // king defending pawns
        const int king_defending_pawns_bonus = 9;
        material[WHITE] += pop_count(king_attacks_white & pawns[WHITE]) * king_defending_pawns_bonus;
        material[BLACK] += pop_count(king_attacks_black & pawns[BLACK]) * king_defending_pawns_bonus;
    }

    // int white_attack_surplus = MIN(0,piece_attackers[WHITE] - piece_defenders[BLACK]);
    // int black_attack_surplus = MIN(0,piece_attackers[BLACK] - piece_defenders[WHITE]);
    int white_king_attack_score = (int)((double)(attack_values[WHITE] * attack_weight[piece_attackers[WHITE] - piece_defenders[BLACK]]) / 100.0);
    int black_king_attack_score = (int)((double)(attack_values[BLACK] * attack_weight[piece_attackers[BLACK] - piece_defenders[WHITE]]) / 100.0);
    //int white_defend_score = (int)((double)(defend_values[WHITE] * attack_weight[piece_defenders[WHITE]]) / 100.0);
    //int black_defend_score = (int)((double)(defend_values[BLACK] * attack_weight[piece_defenders[BLACK]]) / 100.0);

    // safety_penalty[WHITE] *= (1 + black_attack_surplus);
    // safety_penalty[BLACK] *= (1 + white_attack_surplus);

    // int attack_bonus_white = MAX(0,SafetyTable[attack_values[WHITE]]);
    // int attack_bonus_black = MAX(0,SafetyTable[attack_values[BLACK]]);
#ifdef DEBUG
    printf("White attack on black king score: %d\n",white_king_attack_score);
    printf("Black attack on white king score: %d\n",black_king_attack_score);
#endif
    material[WHITE] += MAX(0,white_king_attack_score);// - black_defend_score);
    material[BLACK] += MAX(0,black_king_attack_score); //- white_defend_score);

    // printf("white attackers: %d\n", piece_attackers[WHITE]);
    // printf("white king attack score: %d\n", white_king_attack_score);
    // // printf("white attack bonus: %d\n", attack_bonus_white);
    // printf("white attack values: %d\n", attack_values[WHITE]);
    // // printf("black attack bonus: %d\n", attack_bonus_black);

    // printf("White attackers\n");
    // DebugOutputBB(white_attackers);
    // printf("Black attackers\n");
    // DebugOutputBB(black_attackers);
    // DebugOutputBB(king_attack_box[WHITE]);
    // DebugOutputBB(king_attack_box[BLACK]);

    // if (pos->piece_count[QUEEN + BLACK * 7] == 0) {
    //  safety_penalty[WHITE] /= 2;
    // }
    // if (pos->piece_count[QUEEN + WHITE * 7] == 0) {
    //  safety_penalty[BLACK] /= 2;
    // }
    
    // material[WHITE] += get_attack_surplus_bonus(white_attack_surplus);
    // material[BLACK] += get_attack_surplus_bonus(black_attack_surplus);
    // material[WHITE] -= safety_penalty[WHITE];
    // material[BLACK] -= safety_penalty[BLACK];

    evaluated_positions++;
    // Defenders and attackers near king
    return material[pos->turn] - material[!pos->turn];
}
