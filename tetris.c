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
#include <stdlib.h>
#include <time.h>
#include <termios.h>
#include <sys/select.h>
#include "pieces.h"

// definir a escala do jogo com essas constantes
#define HEIGHT 16
#define WIDTH  20

// código para voltar o cursor do terminal e imprimir no mesmo lugar
#define BACK do { printf("\x1b[%dF", HEIGHT + 1); } while (0);

// valor do tempo entre cada atualização de direção
uint16_t update_ms  = 70;

// tabuleiro, matriz das peças já fixas
uint8_t board[HEIGHT];
unsigned int score = 0;

// cursor invisível
int cursor_x = 0;
int cursor = 0;

Piece curr_piece;

int choose_difficulty(void)
{
    char choice[16];

    while (1) {
        printf("Escolha a dificuldade:\n");
        printf("1. Fácil\n2. Médio\n3. Difícil\n4. Extrema\n> ");
        fflush(stdout);

        if (fgets(choice, sizeof(choice), stdin) == NULL) return 0;
        if (choice[1] != '\n' && choice[1] != '\0') {
            printf("Opção inválida. Escolha de 1 a 4.\n");
            continue;
        }

        switch (choice[0]) {
            case '1': update_ms = 120; return 1;
            case '2': update_ms = 70;  return 1;
            case '3': update_ms = 35;  return 1;
            case '4': update_ms = 15;  return 1;
            default:
                printf("Opção inválida. Escolha de 1 a 4.\n");
        }
    }
}

int piece_anchor_x(const Piece *piece)
{
    int anchor = WIDTH;

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < WIDTH; col++) {
            if ((piece->p[row] & (1u << col)) && col < anchor) {
                anchor = col;
            }
        }
    }

    return anchor == WIDTH ? 0 : anchor;
}

int piece_can_fit(const Piece *piece, int top)
{
    for (int row = 0; row < 4; row++) {
        int board_row = top + row;
        if (piece->p[row] == 0) continue;
        if (board_row >= HEIGHT) return 0;
        if (board_row >= 0 && (board[board_row] & piece->p[row])) return 0;
    }
    return 1;
}

int rotate_curr_piece(void)
{
    uint8_t cells[4][4] = {{0}};
    Piece rotated = {{0}};
    int has_cells = 0;

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < WIDTH; col++) {
            if (!(curr_piece.p[row] & (1u << col))) continue;

            int local_col = col - cursor_x;
            if (local_col < 0 || local_col >= 4) return 0;
            cells[row][local_col] = 1;
            has_cells = 1;
        }
    }

    if (!has_cells) return 0;

    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) {
            if (!cells[row][col]) continue;

            // Os bits crescem para a esquerda na tela; essa transformação gira no sentido horário.
            int rotated_row = 3 - col;
            int rotated_col = row;
            int board_col = cursor_x + rotated_col;
            if (board_col < 0 || board_col >= WIDTH) return 0;
            rotated.p[rotated_row] |= (uint8_t)(1u << board_col);
        }
    }

    if (!piece_can_fit(&rotated, cursor)) return 0;
    curr_piece = rotated;
    return 1;
}

void clear_full_lines(void)
{
    // Uma linha cheia tem todos os bits correspondentes às colunas ligados.
    const uint8_t full_row = (uint8_t)((1u << WIDTH) - 1u);
    static const unsigned int line_scores[] = {0, 100, 300, 500, 800};
    int cleared_lines = 0;
    int write_row = HEIGHT - 1;

    // Copia as linhas não cheias para baixo, ignorando as linhas completas.
    for (int read_row = HEIGHT - 1; read_row >= 0; read_row--) {
        if (board[read_row] == full_row) {
            cleared_lines++;
            continue;
        }
        board[write_row--] = board[read_row];
    }

    // As posições que sobraram no topo ficam vazias.
    while (write_row >= 0) {
        board[write_row--] = 0;
    }

    if (cleared_lines < (int)(sizeof(line_scores) / sizeof(line_scores[0]))) {
        score += line_scores[cleared_lines];
    }
}

void print_board()
{
    for (int i = 0; i < HEIGHT; i++) {

        // print current piece in cursor as 'O'
        if (i >= cursor && i < cursor + 4) {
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
    printf("Score: %u\n", score);
    // scroll back the terminal
    BACK;
}

int descend_cursor()
{
    if (piece_can_fit(&curr_piece, cursor + 1)) {
        cursor++;
        return 0;
    }

    for (int row = 0; row < 4; row++) {
        int board_row = cursor + row;
        if (board_row < 0 && curr_piece.p[row] != 0) return 1;
    }

    for (int row = 0; row < 4; row++) {
        int board_row = cursor + row;
        if (board_row >= 0 && board_row < HEIGHT) {
            board[board_row] |= curr_piece.p[row];
        }
    }
    clear_full_lines();

    cursor = -2;
    curr_piece = random_piece();
    cursor_x = piece_anchor_x(&curr_piece);
    return 0;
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
    Piece shifted = curr_piece;

    for (int row = 0; row < 4; row++) {
        if (dir == 'r') {
            if (shifted.p[row] & 0x01) return;
            shifted.p[row] >>= 1;
        } else if (dir == 'l') {
            if (shifted.p[row] & 0x80) return;
            shifted.p[row] <<= 1;
        } else {
            return;
        }
    }

    if (piece_can_fit(&shifted, cursor)) {
        curr_piece = shifted;
        cursor_x += (dir == 'l') ? 1 : -1;
    }
}

int input(void)
{
    int move_down = 0;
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
                            case 'A': rotate_curr_piece(); break;
                            case 'B': move_down = 1;           break;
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
    return move_down;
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
    srand((unsigned int)time(NULL));
    if (!choose_difficulty()) return 0;
    set_terminal_settings();

    curr_piece = random_piece();
    cursor_x = piece_anchor_x(&curr_piece);
    uint8_t bus = 0;

    while (1) {
        int move_down = input();
        print_board();
        bus = (bus + 1 < 4) ? bus + 1 : 0;
        if ((bus == 0 || move_down) && descend_cursor()) {
            printf("\x1b[%dEGame over! Final score: %u\n", HEIGHT + 1, score);
            break;
        }
        //sleep_ms(200);
    }

    reset_terminal_settings();
}
