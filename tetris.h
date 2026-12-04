#ifndef TETRIS_H
#define TETRIS_H

#include <stdint.h>
#include "pieces.h"

/*
 * Uso básico:
 *   TetrisGame game;
 *   tetris_init(&game, seed);
 *   tetris_set_difficulty(&game, TETRIS_DIFFICULTY_HARD);
 *   tetris_handle_action(&game, TETRIS_ACTION_LEFT);
 *   tetris_tick(&game);  // agendar usando tetris_get_gravity_interval_ms
 *   tetris_render(&game, output_char, context);
 *   score = tetris_get_score(&game);
 *
 * Converta os botões/teclas em TetrisAction na plataforma. A função output_char
 * recebe cada caractere do tabuleiro e da pontuação para desenhá-los no display.
 */
#define TETRIS_WIDTH 8
#define TETRIS_HEIGHT 16

typedef enum {
    TETRIS_ACTION_NONE,       /* Nenhuma ação. */
    TETRIS_ACTION_LEFT,       /* Move a peça uma coluna à esquerda. */
    TETRIS_ACTION_RIGHT,      /* Move a peça uma coluna à direita. */
    TETRIS_ACTION_ROTATE,     /* Rotaciona a peça atual. */
    TETRIS_ACTION_SOFT_DROP   /* Desce a peça uma linha imediatamente. */
} TetrisAction;

typedef enum {
    TETRIS_DIFFICULTY_EASY,
    TETRIS_DIFFICULTY_MEDIUM,
    TETRIS_DIFFICULTY_HARD,
    TETRIS_DIFFICULTY_EXTREME
} TetrisDifficulty;

typedef struct {
    uint8_t board[TETRIS_HEIGHT];
    unsigned int score;
    TetrisDifficulty difficulty;
    int cursor_x;
    int cursor_y;
    Piece current_piece;
    uint32_t random_state;
    int game_over;
} TetrisGame;

/* Callback que recebe cada caractere gerado por tetris_render. */
typedef void (*TetrisOutputFn)(char value, void *context);

/*
 * Configura a dificuldade. Retorna 1 se o valor for válido e 0 se for inválido.
 * A partida começa no nível MEDIUM.
 */
static inline int tetris_set_difficulty(
    TetrisGame *game,
    TetrisDifficulty difficulty)
{
    if (game == 0 ||
        difficulty < TETRIS_DIFFICULTY_EASY ||
        difficulty > TETRIS_DIFFICULTY_EXTREME) {
        return 0;
    }

    game->difficulty = difficulty;
    return 1;
}

/* Retorna a dificuldade atual do jogo. */
static inline TetrisDifficulty tetris_get_difficulty(const TetrisGame *game)
{
    return game->difficulty;
}

/*
 * Retorna o intervalo de gravidade em milissegundos. A plataforma usa esse
 * valor para decidir quando chamar tetris_tick().
 */
static inline uint16_t tetris_get_gravity_interval_ms(const TetrisGame *game)
{
    static const uint16_t intervals[] = {480, 280, 140, 60};
    return intervals[game->difficulty];
}

/* Retorna a pontuação atual sem exigir acesso direto aos campos do estado. */
static inline unsigned int tetris_get_score(const TetrisGame *game)
{
    return game->score;
}

static inline uint32_t tetris_random_next(TetrisGame *game)
{
    uint32_t value = game->random_state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    game->random_state = value;
    return value;
}

static inline Piece tetris_random_piece(TetrisGame *game)
{
    return standard_pieces[tetris_random_next(game) % 7u];
}

static inline int tetris_piece_anchor_x(const Piece *piece)
{
    int anchor = TETRIS_WIDTH;
    int row;
    int col;

    for (row = 0; row < 4; row++) {
        for (col = 0; col < TETRIS_WIDTH; col++) {
            if ((piece->p[row] & (1u << col)) && col < anchor) {
                anchor = col;
            }
        }
    }

    return anchor == TETRIS_WIDTH ? 0 : anchor;
}

static inline int tetris_piece_can_fit(
    const TetrisGame *game,
    const Piece *piece,
    int top)
{
    int row;

    for (row = 0; row < 4; row++) {
        int board_row = top + row;
        if (piece->p[row] == 0) {
            continue;
        }
        if (board_row >= TETRIS_HEIGHT) {
            return 0;
        }
        if (board_row >= 0 && (game->board[board_row] & piece->p[row])) {
            return 0;
        }
    }
    return 1;
}

static inline void tetris_move(TetrisGame *game, int direction)
{
    Piece shifted = game->current_piece;
    int row;

    if (game->game_over || (direction != -1 && direction != 1)) {
        return;
    }

    for (row = 0; row < 4; row++) {
        if (direction > 0) {
            if (shifted.p[row] & 0x01) {
                return;
            }
            shifted.p[row] >>= 1;
        } else {
            if (shifted.p[row] & 0x80) {
                return;
            }
            shifted.p[row] <<= 1;
        }
    }

    if (tetris_piece_can_fit(game, &shifted, game->cursor_y)) {
        game->current_piece = shifted;
        game->cursor_x += direction > 0 ? -1 : 1;
    }
}

static inline void tetris_rotate(TetrisGame *game)
{
    uint8_t cells[4][4] = {{0}};
    Piece rotated = {{0}};
    int has_cells = 0;
    int row;
    int col;

    if (game->game_over) {
        return;
    }

    for (row = 0; row < 4; row++) {
        for (col = 0; col < TETRIS_WIDTH; col++) {
            if (!(game->current_piece.p[row] & (1u << col))) {
                continue;
            }

            {
                int local_col = col - game->cursor_x;
                if (local_col < 0 || local_col >= 4) {
                    return;
                }
                cells[row][local_col] = 1;
                has_cells = 1;
            }
        }
    }

    if (!has_cells) {
        return;
    }

    for (row = 0; row < 4; row++) {
        for (col = 0; col < 4; col++) {
            if (cells[row][col]) {
                int rotated_row = 3 - col;
                int rotated_col = row;
                int board_col = game->cursor_x + rotated_col;
                if (board_col < 0 || board_col >= TETRIS_WIDTH) {
                    return;
                }
                rotated.p[rotated_row] |= (uint8_t)(1u << board_col);
            }
        }
    }

    if (tetris_piece_can_fit(game, &rotated, game->cursor_y)) {
        game->current_piece = rotated;
    }
}

static inline void tetris_clear_lines(TetrisGame *game)
{
    static const unsigned int line_scores[] = {0, 100, 300, 500, 800};
    const uint8_t full_row = (uint8_t)((1u << TETRIS_WIDTH) - 1u);
    int cleared_lines = 0;
    int write_row = TETRIS_HEIGHT - 1;
    int read_row;

    for (read_row = TETRIS_HEIGHT - 1; read_row >= 0; read_row--) {
        if (game->board[read_row] == full_row) {
            cleared_lines++;
        } else {
            game->board[write_row--] = game->board[read_row];
        }
    }

    while (write_row >= 0) {
        game->board[write_row--] = 0;
    }

    if (cleared_lines < (int)(sizeof(line_scores) / sizeof(line_scores[0]))) {
        game->score += line_scores[cleared_lines];
    }
}

/* Avança a gravidade uma linha; fixa a peça quando ela não pode mais descer. */
static inline void tetris_tick(TetrisGame *game)
{
    int row;

    if (game->game_over) {
        return;
    }

    if (tetris_piece_can_fit(game, &game->current_piece, game->cursor_y + 1)) {
        game->cursor_y++;
        return;
    }

    for (row = 0; row < 4; row++) {
        int board_row = game->cursor_y + row;
        if (board_row < 0 && game->current_piece.p[row] != 0) {
            game->game_over = 1;
            return;
        }
    }

    for (row = 0; row < 4; row++) {
        int board_row = game->cursor_y + row;
        if (board_row >= 0 && board_row < TETRIS_HEIGHT) {
            game->board[board_row] |= game->current_piece.p[row];
        }
    }

    tetris_clear_lines(game);
    game->cursor_y = -2;
    game->current_piece = tetris_random_piece(game);
    game->cursor_x = tetris_piece_anchor_x(&game->current_piece);
    if (!tetris_piece_can_fit(game, &game->current_piece, game->cursor_y)) {
        game->game_over = 1;
    }
}

/*
 * Inicia uma nova partida. A mesma seed reproduz a mesma sequência de peças;
 * seed zero usa uma semente padrão.
 */
static inline void tetris_init(TetrisGame *game, uint32_t seed)
{
    int row;

    for (row = 0; row < TETRIS_HEIGHT; row++) {
        game->board[row] = 0;
    }
    game->score = 0;
    game->difficulty = TETRIS_DIFFICULTY_MEDIUM;
    game->cursor_y = -2;
    game->random_state = seed ? seed : 0x6d2b79f5u;
    game->game_over = 0;
    game->current_piece = tetris_random_piece(game);
    game->cursor_x = tetris_piece_anchor_x(&game->current_piece);
}

/*
 * Aplica uma ação abstrata ao jogo. O código da plataforma escolhe a ação
 * correspondente ao botão/tecla; SOFT_DROP executa uma descida imediata.
 */
static inline void tetris_handle_action(TetrisGame *game, TetrisAction action)
{
    if (game->game_over) {
        return;
    }

    switch (action) {
        case TETRIS_ACTION_LEFT:
            tetris_move(game, -1);
            break;
        case TETRIS_ACTION_RIGHT:
            tetris_move(game, 1);
            break;
        case TETRIS_ACTION_ROTATE:
            tetris_rotate(game);
            break;
        case TETRIS_ACTION_SOFT_DROP:
            tetris_tick(game);
            break;
        case TETRIS_ACTION_NONE:
        default:
            break;
    }
}

static inline void tetris_output_text(
    TetrisOutputFn output,
    void *context,
    const char *text)
{
    while (*text) {
        output(*text++, context);
    }
}

static inline void tetris_output_unsigned(
    TetrisOutputFn output,
    void *context,
    unsigned int value)
{
    char digits[10];
    unsigned int count = 0;

    do {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0 && count < sizeof(digits));

    while (count > 0) {
        output(digits[--count], context);
    }
}

/*
 * Envia o tabuleiro (caracteres e quebras de linha) e a pontuação ao callback.
 * A plataforma controla como limpar e atualizar seu display.
 */
static inline void tetris_render(
    const TetrisGame *game,
    TetrisOutputFn output,
    void *context)
{
    int row;

    if (game == 0 || output == 0) {
        return;
    }

    for (row = 0; row < TETRIS_HEIGHT; row++) {
        int col;
        for (col = TETRIS_WIDTH - 1; col >= 0; col--) {
            char cell = '.';
            uint8_t bit = (uint8_t)(1u << col);
            if (game->board[row] & bit) {
                cell = 'X';
            } else if (row >= game->cursor_y &&
                       row < game->cursor_y + 4 &&
                       (game->current_piece.p[row - game->cursor_y] & bit)) {
                cell = 'O';
            }
            output(cell, context);
            output(' ', context);
        }
        output('\n', context);
    }

    tetris_output_text(output, context, "Score: ");
    tetris_output_unsigned(output, context, tetris_get_score(game));
    output('\n', context);
}

#endif
