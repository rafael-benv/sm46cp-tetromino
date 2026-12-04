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

int main(void)
{
    TetrisGame game;
    struct termios terminal;
    unsigned int gravity_counter = 0;
    int quit = 0;

    if (!isatty(STDIN_FILENO)) {
        fputs("Execute o jogo em um terminal interativo para usar o teclado.\n", stderr);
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

    tetris_init(&game, (uint32_t)time(NULL));
    fputs("\033[2J\033[H", stdout);

    while (!game.game_over && !quit) {
        TetrisAction action = read_action(70, &quit);
        tetris_handle_action(&game, action);

        if (action == TETRIS_ACTION_NONE) {
            gravity_counter++;
            if (gravity_counter >= 4) {
                tetris_tick(&game);
                gravity_counter = 0;
            }
        } else if (action == TETRIS_ACTION_SOFT_DROP) {
            gravity_counter = 0;
        }

        fputs("\033[H", stdout);
        tetris_render(&game, write_output, stdout);
        fputs("Setas: mover/rotacionar/descer | Q: sair\n", stdout);
        fputs("\033[J", stdout);
        fflush(stdout);
    }

    if (game.game_over) {
        fputs("Game over!\n", stdout);
    } else if (quit) {
        fputs("Jogo encerrado.\n", stdout);
    }

    if (tcsetattr(STDIN_FILENO, TCSANOW, &original_terminal) != 0) {
        perror("tcsetattr");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
