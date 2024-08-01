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
static const int opening_pawn_map[2][64] = {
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

static const int endgame_pawn_map[2][64] = {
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


static U64 pawn_spans[2][64];
// for each gamestate and color
U64 passed_pawn_squares[2][64];
U64 neighbor_files[64];
// are there any opposing pawns in front of this square on the neighboring files?
U64 neighbor_file_spans[2][64];

U64 sqr_file[64];
U64 sqr_rank[64];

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

static U64 seventh_rank[2] = {Rank7BB,Rank2BB};
static int chebyshev_dist[64][64];
static int in_attack_range[64][64];

static U64 king_attack_boxes[64];
static U64 king_attack_ring[64];

static int get_chebyshev_dist(U16 sqr_1, U16 sqr_2) {
    return MAX(abs((sqr_1 % 8) - (sqr_2 % 8)), abs((sqr_1 / 8) - (sqr_2 / 8)));
}

static inline int is_near(U16 sqr, U16 king) {
    return chebyshev_dist[sqr][king] <= 3;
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
    for (U16 file=0;file<4; file++) {
        for (U16 rank=0;rank<3;rank++) {
            U16 white_sqr = c4 + file + (rank*8);
            U16 black_sqr = c7 + file + (rank*8);
            set_bit(minor_piece_space[WHITE],white_sqr);
            set_bit(minor_piece_space[BLACK],black_sqr);
        }
    }

    for (int sqr=a8; sqr<=h1; sqr++) {
        king_attack_ring[sqr] = 0ULL;
        king_attack_ring[sqr] = piece_attacks[KING][sqr];
        for (int sqr2=a8; sqr2<=h1; sqr2++) {
            chebyshev_dist[sqr][sqr2] = get_chebyshev_dist((U16)sqr, (U16)sqr2);
            in_attack_range[sqr][sqr2] = is_near((U16)sqr, (U16)sqr2);
            if (chebyshev_dist[sqr][sqr2] == 2) {
                set_bit(king_attack_ring[sqr],sqr2);
            }
        }
        neighbor_files[sqr] = 0ULL;
        if (sqr % 8 != 0) {
            neighbor_files[sqr] |= fileBB((sqr%8)-1);
        } if (sqr % 8 != 7) {
            neighbor_files[sqr] |= fileBB((sqr%8)+1);
        }

        king_attack_boxes[sqr] = piece_attacks[KING][sqr];
        U64 iter = king_attack_boxes[sqr];
        while (iter) {
            U16 o_sqr = pop_lsb(&iter);
            king_attack_boxes[sqr] |= piece_attacks[KING][o_sqr];
        }
        set_bit(king_attack_boxes[sqr],sqr);

        pawn_spans[WHITE][sqr] = span_front_north(square_bb(sqr));
        pawn_spans[BLACK][sqr] = span_front_south(square_bb(sqr));
        

        passed_pawn_squares[WHITE][sqr] = pawn_spans[WHITE][sqr];
        passed_pawn_squares[BLACK][sqr] = pawn_spans[BLACK][sqr];
        if (sqr % 8 != 0) {
            passed_pawn_squares[WHITE][sqr] |= (pawn_spans[WHITE][sqr] >> 1);
            passed_pawn_squares[BLACK][sqr] |= (pawn_spans[BLACK][sqr] >> 1);
        } if (sqr % 8 != 7) {
            passed_pawn_squares[WHITE][sqr] |= (pawn_spans[WHITE][sqr] << 1);
            passed_pawn_squares[BLACK][sqr] |= (pawn_spans[BLACK][sqr] << 1);
        }

        neighbor_file_spans[WHITE][sqr] = (passed_pawn_squares[WHITE][sqr] & neighbor_files[sqr]);
        neighbor_file_spans[BLACK][sqr] = (passed_pawn_squares[BLACK][sqr] & neighbor_files[sqr]);

        bishop_control_map[sqr] = (U8)pop_count(piece_attacks[BISHOP][sqr]);

        sqr_file[sqr] = fileBB(sqr % 8);
        sqr_rank[sqr] = rankBB(sqr / 8);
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
    38,
    70,
    82,
    90,
    95,
    97
};


static int king_in_center_map[64] = {
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0,
    0,1,4,9,9,4,1,0
};

inline int FlatEvalfuate(Position *pos) {
    int material[2] = {0};
    U64 pieces = pos->pieceBB[ANY];
    while (pieces) {
        U16 sqr = pop_lsb(&pieces);
        Color color = PositionGetColor(pos,sqr);
        PieceType pt = PositionGetPiece(pos,sqr);
        material[color] += get_piece_value(pt)*10;
    }
    return material[pos->turn] - material[!pos->turn];
}

inline void calc_piece_attack_defend_scores(PieceType pt, Color color, U64 attacks, Position *pos, int *king_attacks, int *king_attack_points, int *king_defenders, int *king_defend_points) {
    int attack_score = pop_count_32(attacks & king_attack_ring[pos->king_squares[!color]]);
    int mult;
    if (attack_score) {
        mult = 2;
    } else {
        attack_score = pop_count_32(attacks & attacks_bb(pt,pos->king_squares[!color],pos->pieceBB[ANY]));
        mult = 1;
    }
    king_attack_points[color] += attack_score * piece_attack_strength[pt]*mult;
    king_attacks[color] += (attack_score ? 1 : 0);

    int defend_score = pop_count_32(attacks & king_attack_ring[pos->king_squares[color]]);
    if (defend_score) {
        mult = 2;
    } else {
        defend_score = pop_count_32(attacks & attacks_bb(pt,pos->king_squares[color],pos->pieceBB[ANY]));
        mult = 1;
    }
    king_defend_points[color] += defend_score * piece_attack_strength[pt]*mult;
    king_defenders[color] += (defend_score ? 1 : 0);
}


inline int FlatEvaluate(Position *pos) {
    int opening[2] = {0};
    int endgame[2] = {0};

    int king_attacks[2] = {0};
    int king_defenders[2] = {0};
    int king_attack_points[2] = {0};
    int king_defend_points[2] = {0};

    U64 control[2] = {0};
    U64 pawn_control[2] = {0};
    U64 passers[2] = {0};

    // int king_attacker_count[2] = {0};

    // start with pawn structure
    U64 pawns[2] = {pos->pieceBB[PAWN] & pos->colorBB[WHITE],pos->pieceBB[PAWN] & pos->colorBB[BLACK]};
    {
        for (Color color=WHITE;color<=BLACK;color++) {
            U64 pawn_iter = pawns[color];
            pawn_control[color] = color == WHITE ? pawns[color] >> 8 : pawns[color] << 8;
            pawn_control[color] = ((pawn_control[color] & not_a_file) >> 1) | ((pawn_control[color] & not_h_file) << 1);
            control[color] |= pawn_control[color];

            while (pawn_iter) {
                U16 sqr = pop_lsb(&pawn_iter);

                opening[color] += get_piece_value(PAWN)*10;
                endgame[color] += get_piece_value(PAWN)*10;

                opening[color] += opening_pawn_map[color][sqr]*5;
                endgame[color] += endgame_pawn_map[color][sqr]*7;

                // doubled pawns
                const int doubled_count = pop_count_32(pawn_spans[color][sqr] & pawns[color]);
                opening[color] -= doubled_count*30;
                endgame[color] -= doubled_count*130;

                // isolated pawn
                int isolated = !more_than_one(neighbor_files[sqr] & pawns[color]);
                opening[color] -= isolated*35;
                endgame[color] -= isolated*90;
                
                // passed pawns
                int passed = (passed_pawn_squares[color][sqr] & pawns[!color]) == 0;

                if (passed) {
                    opening[color] += 30;
                    endgame[color] += 100;
                    set_bit(passers[color],sqr);
                }
            }
        }
    }

    U64 outposts[2] = {0};
    U64 holes[2] = {0};
    for (Color color=WHITE;color<=BLACK;color++) {
        outposts[color] = (~pos->colorBB[color]) & (pawn_control[color] & (color == WHITE ? black_half : white_half)) & ~(pawn_control[!color]);
        holes[color] = outposts[color];
        U64 iter = outposts[color];
        while (iter) {
            U16 sqr = pop_lsb(&iter);
            if (neighbor_file_spans[color][sqr] & pawns[!color]) {
                holes[color] ^= square_bb(sqr);
            }
        }
        outposts[color] ^= holes[color];
    }
    // DebugOutputBB(outposts[WHITE]);
    // DebugOutputBB(outposts[BLACK]);
    
    // Knights
    for (Color color=WHITE;color<=BLACK;color++) {
        U64 knights=pos->pieceBB[KNIGHT] & pos->colorBB[color];
        while (knights) {
            U16 sqr = pop_lsb(&knights);
            opening[color] += get_piece_value(KNIGHT)*10;
            endgame[color] += get_piece_value(KNIGHT)*10;

            // opening[color] += centralized_knight_map[sqr]*12;
            // mobility
            U64 attacks = piece_attacks[KNIGHT][sqr];
            control[color] |= attacks;

            // bonus for attacking enemy pawns
            int piece_attacking_bonus = pop_count_32(attacks & pawns[!color]);
            opening[color] += piece_attacking_bonus * 20;
            endgame[color] += piece_attacking_bonus * 25;

            // bonus for outposts and bonus for attacking an outpost
            opening[color] += (get_bit(outposts[color],sqr) != 0) * 45;
            opening[color] += (pop_count_32(attacks & outposts[color])) * 15;
            opening[color] += (get_bit(holes[color],sqr) != 0) * 60;
            opening[color] += (pop_count_32(attacks & holes[color])) * 25;


            // decrease value as pawns disappear
            // each time a pawn is lost, the knights all decrease by 0.4 cp
            opening[color] -= (16 - (pos->piece_count[PAWN + WHITE*7] + pos->piece_count[PAWN + BLACK*7])) * 4;

            calc_piece_attack_defend_scores(KNIGHT,color,attacks,pos,king_attacks,king_attack_points,king_defenders,king_defend_points);
            attacks &= ~pos->colorBB[color];
            U64 movement_squares = attacks & ~pawn_control[!color];
            int mobility = pop_count_32(movement_squares);
            opening[color] += mobility * 15;
            endgame[color] += mobility * 10;

            // int advancement_mobility = pop_count_32(movement_squares & ~(color == WHITE ? black_half : white_half));
            // opening[color] += advancement_mobility * 20;
            // int attack_score = pop_count_32(attacks & king_attack_ring[pos->king_squares[!color]]);
            // int mult;
            // if (attack_score) {
            //     mult = 2;
            // } else {
            //     attack_score = pop_count_32(attacks & attacks_bb(KNIGHT,pos->king_squares[!color],pos->pieceBB[ANY]));
            //     mult = 1;
            // }
            // king_attack_points[color] += attack_score * piece_attack_strength[KNIGHT]*mult;
            // king_attacks[color] += (attack_score ? 1 : 0);
        }
    }

    // Bishops
    for (Color color=WHITE;color<=BLACK;color++) {
        U64 bishops=pos->pieceBB[BISHOP] & pos->colorBB[color];
        while (bishops) {
            U16 sqr = pop_lsb(&bishops);
            opening[color] += get_piece_value(BISHOP)*10;
            endgame[color] += get_piece_value(BISHOP)*10;
            // mobility
            U64 attacks = attacks_bb(BISHOP,sqr,pos->pieceBB[ANY]);
            control[color] |= attacks;
            // bonus for attacking enemy pieces
            int piece_attacking_bonus = pop_count_32(attacks & pawns[!color]);
            opening[color] += piece_attacking_bonus * 20;
            endgame[color] += piece_attacking_bonus * 25;

            // int king_attacks_close = pop_count_32(attacks & king_attack_boxes[pos->king_squares[!color]]);
            // int king_attacks_far = pop_count_32(attacks & king_attack_ring[pos->king_squares[!color]]);
            // king_attack_points[color] += (king_attacks_close+king_attacks_far) * piece_attack_strength[BISHOP];
            // king_attacks[color] += (king_attacks_close + king_attacks_far >= 2) ? 1 : 0;
            opening[color] += (get_bit(outposts[color],sqr) != 0) * 25;
            opening[color] += (pop_count_32(attacks & outposts[color])) * 10;
            opening[color] += (get_bit(holes[color],sqr) != 0) * 50;
            opening[color] += (pop_count_32(attacks & holes[color])) * 20;

            attacks &= ~pos->colorBB[color];
            int mobility = pop_count_32(attacks);
            opening[color] += mobility * 10;
            endgame[color] += mobility * 15;

            calc_piece_attack_defend_scores(BISHOP,color,attacks,pos,king_attacks,king_attack_points,king_defenders,king_defend_points);


            // pawns on same color
        }
    }

    // Rooks
    for (Color color=WHITE;color<=BLACK;color++) {
        U64 rooks=pos->pieceBB[ROOK] & pos->colorBB[color];
        while (rooks) {
            U16 sqr = pop_lsb(&rooks);
            opening[color] += get_piece_value(ROOK)*10;
            endgame[color] += get_piece_value(ROOK)*10;
            // mobility
            U64 attacks = attacks_bb(ROOK,sqr,pos->pieceBB[ANY]);
            control[color] |= attacks;

            // int king_attacks_close = pop_count_32(attacks & king_attack_boxes[pos->king_squares[!color]]);
            // int king_attacks_far = pop_count_32(attacks & king_attack_ring[pos->king_squares[!color]]);
            // king_attack_points[color] += (king_attacks_close+king_attacks_far) * piece_attack_strength[ROOK];
            // king_attacks[color] += (king_attacks_close + king_attacks_far >= 2) ? 1 : 0;

            attacks &= ~pos->colorBB[color];

            int mobility = pop_count_32(attacks);
            int attack_count = pop_count_32(attacks & pos->colorBB[!color]);

            opening[color] += mobility * 7;
            endgame[color] += (mobility - 4) * 12;

            // mobility
            opening[color] += attack_count * 10;
            endgame[color] += attack_count * 10;

            // rnbqkb1r/pp1ppp1p/5np1/8/3QP3/2N5/PPP2PPP/R1B1KBNR w KQkq - 1 5 moves d4c4 b8c6
            // why does c1g5 make eval go up so much

            calc_piece_attack_defend_scores(ROOK,color,attacks,pos,king_attacks,king_attack_points,king_defenders,king_defend_points);


            // // rook on 7th
            // int seventh_bonus = (sqr / 8) == (color == WHITE ? 1 : 6);
            // opening[color] += seventh_bonus * 20;

            // we don't really need to give it an open file bonus because it already has a bonus for the amount of moves it can make
            // // open file
            U64 pawns_in_front = (pawn_spans[color][sqr] & pos->pieceBB[PAWN]);
            if (pawns_in_front == 0) {
                // open file
                opening[color] += 60;
                endgame[color] += 30;
            } else if (!more_than_one(pawns_in_front)) {
                int similar_pawns_in_front = pop_count_32(pawns_in_front & pos->colorBB[color]);
                // int enemy_pawns_in_front = pop_count_32(pawns_in_front & pos->colorBB[!color]);
                if (similar_pawns_in_front) {
                    if (pawns_in_front & passers[color]) {
                        // tarrasch rule
                        opening[color] += 10;
                        endgame[color] += 40;
                    } else {
                        opening[color] += 10;
                        endgame[color] += 20;
                    }
                } else {
                    // semi open file attacking enemy pawn
                    opening[color] += 30;
                    endgame[color] += 20;
                }
            }

            // if (pawns_in_front == 0) {
            //     opening[color] += 18;
            //     endgame[color] += 30;
            // } else if (!similar_pawns_in_front || !enemy_pawns_in_front) {
            //     if (similar_pawns_in_front && !enemy_pawns_in_front) {
            //         opening[color] += 8;
            //         endgame[color] += 20;
            //     } else {
            //         opening[color] += 13;
            //         endgame[color] += 22;
                    // pinning pawn to king bonus
                    // int xray_king = get_bit(piece_attacks[ROOK][sqr],pos->king_squares[!color]);
                    // opening[color] += xray_king * 8;
                    // endgame[color] += xray_king * 25;
            //     }
            // }

            // // connected rooks
            // int connected = (defended_rooks & sqr_rank[sqr]) != 0;
            // opening[color] += connected * 12;
            // U64 defended_rooks = attacks & pos->pieceBB[ROOK] & pos->colorBB[color];
            // int doubled = (defended_rooks & sqr_file[sqr]) != 0;
            // opening[color] += doubled * 18;
            // endgame[color] += doubled * 10;
        }
    }

    // Queens
    for (Color color=WHITE;color<=BLACK;color++) {
        U64 queens=pos->pieceBB[QUEEN] & pos->colorBB[color];
        while (queens) {
            U16 sqr = pop_lsb(&queens);
            opening[color] += get_piece_value(QUEEN)*10;
            endgame[color] += get_piece_value(QUEEN)*10;

            U64 attacks = attacks_bb(QUEEN,sqr,pos->pieceBB[ANY]);
            control[color] |= attacks;

            calc_piece_attack_defend_scores(QUEEN,color,attacks,pos,king_attacks,king_attack_points,king_defenders,king_defend_points);

            attacks &= ~pos->colorBB[color];
            int attack_count = pop_count_32(attacks);
            opening[color] += attack_count;
            endgame[color] += attack_count * 2;
        }
    }

    // King
    for (Color color=WHITE;color<=BLACK;color++) {
        U16 sqr = pos->king_squares[color];
        // safety
        // king in center penalty
        opening[color] -= king_in_center_map[sqr]*6;
        // king activity
        // opening[color] -= centralized_knight_map[sqr] * 4;
        endgame[color] += centralized_knight_map[sqr] * 10;

        U64 attacks = piece_attacks[KING][sqr];
        control[color] |= attacks;
    }

    // minor piece undefended penalty
    // remember not to have any code anywhere that gives a bonus for a piece being defended
    for (Color color=WHITE;color<=BLACK;color++) {
        U64 minors = pos->colorBB[color] & (pos->pieceBB[KNIGHT] | pos->pieceBB[BISHOP]);
        int undefended_count = pop_count_32(minors & (~control[color]));
        opening[color] -= undefended_count * 10;
        endgame[color] -= undefended_count * 10;
        
        // protected pawn bonus
        int protected_pawns = pop_count_32(control[color] & pawns[color]);
        opening[color] += protected_pawns * 5;
        endgame[color] += protected_pawns * 10;

        // attacks        
        int attack_score=0;
        int attack_surplus = king_attacks[color] - king_defenders[!color];
        if (attack_surplus >= 2) {
            int attack_mult;
            int enemy_defend_mult;
            if (king_attacks[color] == 2) {
                attack_mult = 4;
            } else if (king_attacks[color] == 3) {
                attack_mult = 6;
            } else if (king_attacks[color] == 4) {
                attack_mult = 9;
            } else {
                attack_mult = 15;
            } if (king_defenders[!color] == 0) {
                enemy_defend_mult = 0;
            } else if (king_defenders[!color] == 1) {
                enemy_defend_mult = 1;
            } else if (king_defenders[!color] == 2) {
                enemy_defend_mult = 3;
            } else if (king_defenders[!color] == 3) {
                enemy_defend_mult = 5;
            } else if (king_defenders[!color] == 4) {
                enemy_defend_mult = 8;
            } else {
                enemy_defend_mult = 15;
            }

            attack_score = king_attack_points[color] * attack_mult;
            int enemy_defend_score = king_defend_points[!color] * enemy_defend_mult;
            attack_score = MAX(0,attack_score-enemy_defend_score);
            // opening[color] += attack_score;
            // endgame[color] += attack_score;
            // printf("%d attackers\n",king_attacks[color]);
            // printf("%d attack points\n",king_attack_points[color]);
            // printf("%d attack score\n",attack_score);
        }
    }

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

    // opening[pos->turn] += 50;

    int opening_eval = opening[WHITE] - opening[BLACK];
    int endgame_eval = endgame[WHITE] - endgame[BLACK];

    int eval = ((opening_eval * (256-phase)) + (endgame_eval * phase)) / 256;
    
    return (pos->turn == WHITE ? eval : -eval);
}
