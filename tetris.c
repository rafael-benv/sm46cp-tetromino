/*
 * Tetris em linguagem C
 *
 * Como funciona o Tetris: O objetivo é encaixar as peças aleatórias que caem,
 * sem deixar que o tabuleiro transborde. Quando uma linha inteira está
 * completa, essa linha some para abrir espaço. Se o jogador fechar 4 linhas ao
 * mesmo tempo, ele faz um Tetris, e ganha mais pontos. A peça atual pode ser
 * rotacionada.
 *
 * Lógica do código: O tabuleiro começa vazio, e então um cursor invisível vai
 * descendo na tela. Esse cursor define a posição onde a peça atual é desenhada.
 * Para que o cursor se mova para os lados, a peça não pode ter colisão com o
 * tabuleiro, e isso é checado por instrução de AND (peça[] & tabuleiro[]). O
 * jogador controla a peça atual até haver colisão com a parte debaixo da peça,
 * e então ela é fixada no tabuleiro. O cursor sobe para a posição inicial, e
 * outra peça é escolhida como atual.
 */

#include <stdio.h>
#include <unistd.h>
#include <stdint.h>
#include <time.h>
#include <termios.h>
#include <sys/select.h>

// struct de peça, uma matriz binária de 4x8 (4x4 é possível, mas o código
// ficaria muito bagunçado)
typedef struct piece {
    uint8_t p[4];
} Piece;

// definir a escala do jogo com essas constantes
#define HEIGHT 16
#define WIDTH  8

// código para voltar o cursor do terminal e imprimir no mesmo lugar
#define BACK do { printf("\x1b[%dF", HEIGHT); } while (0);

// valor do tempo entre cada atualização de direção
uint16_t update_ms  = 70;

// tabuleiro, matriz das peças já fixas
uint8_t board[HEIGHT];

// cursor invisível
int cursor_x = 0;
int cursor_y = 0;

Piece t = {
    0b00000000,
    0b00001000,
    0b00011100,
    0b00000000,
};

Piece square = {
    0b00001000,
    0b00011100,
    0b00000000,
    0b00000000,
};

Piece  = {
    0b00001000,
    0b00011100,
    0b00000000,
    0b00000000,
};

Piece curr_piece;

void print_board()
{
    for (int i = 0; i < HEIGHT; i++) {

        // print current piece in cursor as 'O'
        if (i >= cursor && i < cursor + 2) {
            for (int j = WIDTH - 1; j >= 0; j--) {
                if (board[i] >> j & 0x01) {
                    printf("X ");
                }
                else if ((curr_piece.p[i - cursor]) >> j & 0x01) {
                    printf("O ");
                }
                else {
                    printf(". ");
                }
            }
        }
        // print the fixed board as 'X'
        else {
            for (int j = WIDTH - 1; j >= 0; j--) {
                if (board[i] >> j & 0x01) {
                    printf("X ");
                }
                else {
                    printf(". ");
                }
            }
        }
        printf("\n");
    }
    // scroll back the terminal
    BACK;
}

void descend_cursor()
{
    if (
            // check piece overlap with fixed board
            !(
                (board[cursor + 2] & curr_piece.p[1]) ||
                (board[cursor + 3] & curr_piece.p[2]) ||
                (board[cursor + 4] & curr_piece.p[3])
             )
            &&
            // check bottom of the board
            (
             cursor < (HEIGHT - 2)
            )
       ) {
        cursor++;
    }
    // if collision is found, place piece and reset cursor
    else {
        board[cursor]     |= curr_piece.p[0];
        board[cursor + 1] |= curr_piece.p[1];
        board[cursor + 2] |= curr_piece.p[2];
        board[cursor + 3] |= curr_piece.p[3];
        cursor = -2;
        curr_piece = t;
    }
}

void sleep_ms(int ms)
{
    struct timespec t, r;
    t.tv_sec = 0;
    t.tv_nsec = ms * 10e5;
    while (nanosleep(&t, &r) == -1) {
    }
}

void shift_curr_piece(char dir)
{
    switch (dir) {
    case 'r':
        if (
                (curr_piece.p[0] | curr_piece.p[1] | curr_piece.p[2] | curr_piece.p[3] ) & 0x01
                ||
                (curr_piece.p[0] >> 1 & board[cursor    ] |
                 curr_piece.p[1] >> 1 & board[cursor + 1] |
                 curr_piece.p[2] >> 1 & board[cursor + 2] |
                 curr_piece.p[3] >> 1 & board[cursor + 3]
                )
           );
        else {
            curr_piece.p[0] >>= 1;
            curr_piece.p[1] >>= 1;
            curr_piece.p[2] >>= 1;
            curr_piece.p[3] >>= 1;
        }
        break;
    case 'l':
        if (
                (curr_piece.p[0] | curr_piece.p[1] | curr_piece.p[2] | curr_piece.p[3] ) & 0x80
                ||
                (curr_piece.p[0] << 1 & board[cursor    ] |
                 curr_piece.p[1] << 1 & board[cursor + 1] |
                 curr_piece.p[2] << 1 & board[cursor + 2] |
                 curr_piece.p[3] << 1 & board[cursor + 3]
                )
           );
        else {
            curr_piece.p[0] <<= 1;
            curr_piece.p[1] <<= 1;
            curr_piece.p[2] <<= 1;
            curr_piece.p[3] <<= 1;
        }
        break;
    }
}

void input()
{
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);

    struct timeval tv;
    tv.tv_sec = update_ms / 1000;
    tv.tv_usec = (update_ms % 1000) * 1000;

    // select() returns > 0 if data is ready, 0 on timeout, -1 on error
    int val = select(STDIN_FILENO + 1, &readfds, NULL, NULL, &tv);

    if (val > 0) {
        char c;
        if (read(STDIN_FILENO, &c, 1) == 1 && c != 'q') {
            if (c == '\033') {
                char seq[2];
                if (read(STDIN_FILENO, &seq[0], 1) == 1 &&
                        read(STDIN_FILENO, &seq[1], 1) == 1) {
                    if (seq[0] == '[') {
                        switch (seq[1]) {
                            case 'C': shift_curr_piece('r');    break;
                            case 'D': shift_curr_piece('l');    break;
                        }
                    }
                }
            }
        }
        tcflush(fileno(stdin), TCIFLUSH);
    }

    select(0, NULL, NULL, NULL, &tv);
}

struct termios oldt, newt;
void set_terminal_settings()
{
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
}

void reset_terminal_settings()
{
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
}

int main(void)
{
    set_terminal_settings();

    curr_piece = t;
    uint8_t bus = 0;

    while (1) {
        input();
        print_board();
        bus = (bus + 1 < 4) ? bus + 1 : 0;
        if (bus == 0) descend_cursor();
        //sleep_ms(200);
    }

    reset_terminal_settings();
}
