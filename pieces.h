// Nesse arquivo definimos as 7 peças básicas do Tetris.

#ifndef PIECES_H
#define PIECES_H

#include <stdint.h>
#include <stdlib.h>

typedef struct piece {
    uint8_t p[4];
} Piece;

// Cada peça usa quatro linhas de bits e deve caber em uma matriz local 4x4.
// Os bits de cada linha indicam as colunas do tabuleiro.
static const Piece I = {
    0b00001111, 
    0b00000000, 
    0b00000000, 
    0b00000000
};

static const Piece O = {
    0b00001100, 
    0b00001100, 
    0b00000000, 
    0b00000000
};

static const Piece T = {
    0b00000100,
    0b00001110,
    0b00000000, 
    0b00000000
};

static const Piece S = {
    0b00000110, 
    0b00001100, 
    0b00000000, 
    0b00000000
};

static const Piece Z = {
    0b00000000,
    0b00110000,
    0b00011000,
    0b00000000
};

static const Piece J = {
    0b00000000,
    0b00000100, 
    0b00011100,
    0b00000000
};

static const Piece L = {
    0b00000000, 
    0b00010000, 
    0b00011100, 
    0b00000000
};

static const Piece standard_pieces[7] = {I, O, T, S, Z, J, L};

static inline Piece random_piece(void)
{
    return standard_pieces[rand() % 7];
}

#endif