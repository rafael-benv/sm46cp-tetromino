#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <termios.h>
#include <unistd.h>
#include <sys/select.h>

#include "tetris.h"

static struct termios original_terminal;

/*
 * Este frontend converte teclas em TetrisAction e envia a renderização ao
 * terminal; o núcleo só recebe ações e um callback, sem depender de teclado.
 */
static void write_output(char value, void *context)
{
    FILE *stream = context;
    fputc(value, stream);
}

static TetrisAction read_action(int timeout_ms, int *quit)
{
    fd_set readfds;
    struct timeval timeout;
    unsigned char key;
    int ready;

    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    timeout.tv_sec = timeout_ms / 1000;
    timeout.tv_usec = (timeout_ms % 1000) * 1000;
    ready = select(STDIN_FILENO + 1, &readfds, NULL, NULL, &timeout);
    if (ready <= 0 || read(STDIN_FILENO, &key, 1) != 1) {
        return TETRIS_ACTION_NONE;
    }

    if (key == 'q' || key == 'Q') {
        *quit = 1;
        return TETRIS_ACTION_NONE;
    }

    if (key != '\033') {
        return TETRIS_ACTION_NONE;
    }

    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    timeout.tv_sec = 0;
    timeout.tv_usec = 10000;
    if (select(STDIN_FILENO + 1, &readfds, NULL, NULL, &timeout) <= 0 ||
        read(STDIN_FILENO, &key, 1) != 1 || key != '[') {
        return TETRIS_ACTION_NONE;
    }

    if (read(STDIN_FILENO, &key, 1) != 1) {
        return TETRIS_ACTION_NONE;
    }

    switch (key) {
        case 'A': return TETRIS_ACTION_ROTATE;
        case 'B': return TETRIS_ACTION_SOFT_DROP;
        case 'C': return TETRIS_ACTION_RIGHT;
        case 'D': return TETRIS_ACTION_LEFT;
        default: return TETRIS_ACTION_NONE;
    }
}

static int choose_difficulty(TetrisDifficulty *difficulty)
{
    char choice[16];

    while (1) {
        fputs("Dificuldade: 1. Fácil  2. Médio  3. Difícil  4. Extrema\n> ", stdout);
        fflush(stdout);
        if (fgets(choice, sizeof(choice), stdin) == NULL) {
            return 0;
        }

        if (choice[1] != '\n' && choice[1] != '\0') {
            fputs("Escolha uma opção de 1 a 4.\n", stdout);
            continue;
        }

        switch (choice[0]) {
            case '1': *difficulty = TETRIS_DIFFICULTY_EASY; return 1;
            case '2': *difficulty = TETRIS_DIFFICULTY_MEDIUM; return 1;
            case '3': *difficulty = TETRIS_DIFFICULTY_HARD; return 1;
            case '4': *difficulty = TETRIS_DIFFICULTY_EXTREME; return 1;
            default:
                fputs("Escolha uma opção de 1 a 4.\n", stdout);
        }
    }
}

int main(void)
{
    TetrisGame game;
    struct termios terminal;
    TetrisDifficulty difficulty;
    int quit = 0;

    if (!isatty(STDIN_FILENO)) {
        fputs("Execute o jogo em um terminal interativo para usar o teclado.\n", stderr);
        return EXIT_FAILURE;
    }

    if (!choose_difficulty(&difficulty)) {
        fputs("Não foi possível ler a dificuldade.\n", stderr);
        return EXIT_FAILURE;
    }

    tetris_init(&game, (uint32_t)time(NULL));
    if (!tetris_set_difficulty(&game, difficulty)) {
        fputs("Dificuldade inválida.\n", stderr);
        return EXIT_FAILURE;
    }

    if (tcgetattr(STDIN_FILENO, &original_terminal) != 0) {
        perror("tcgetattr");
        return EXIT_FAILURE;
    }

    terminal = original_terminal;
    terminal.c_lflag &= (tcflag_t)~(ICANON | ECHO);
    if (tcsetattr(STDIN_FILENO, TCSANOW, &terminal) != 0) {
        perror("tcsetattr");
        return EXIT_FAILURE;
    }

    fputs("\033[2J\033[H", stdout);

    while (!game.game_over && !quit) {
        TetrisAction action = read_action(
            (int)tetris_get_gravity_interval_ms(&game),
            &quit);
        tetris_handle_action(&game, action);
        if (action == TETRIS_ACTION_NONE) {
            tetris_tick(&game);
        }

        fputs("\033[H", stdout);
        tetris_render(&game, write_output, stdout);
        fputs("Setas: mover/rotacionar/descer | Q: sair\n", stdout);
        fputs("\033[J", stdout);
        fflush(stdout);
    }

    if (game.game_over) {
        printf("Game over! Pontuação final: %u\n", tetris_get_score(&game));
    } else if (quit) {
        fputs("Jogo encerrado.\n", stdout);
    }

    if (tcsetattr(STDIN_FILENO, TCSANOW, &original_terminal) != 0) {
        perror("tcsetattr");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
