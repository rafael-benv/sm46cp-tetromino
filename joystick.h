#ifndef JOYSTICK_H
#define JOYSTICK_H

#include <stdint.h>
#include <msp430.h>
#include "tetris.h"

/*
 * Joystick para o MSP430G2553 (LaunchPad MSP-EXP430G2).
 *
 * Pinagem:
 *   VRx da manopla  -> P1.4 (A4)
 *   VRy da manopla  -> P1.0 (A0)  -- retirar o jumper do LED1 (J5)
 *   Chave de rotação -> P2.1, ligada ao GND (pode ser o SW da manopla)
 *   Chave S2        -> P1.3, a chave S2 da própria LaunchPad
 *   +5V da manopla  -> VCC 3,3 V (nunca 5 V nas entradas do MSP430)
 *
 * P1.5 (UCB0CLK) e P1.7 (UCB0SIMO) ficam livres para o SPI do MAX7219.
 *
 * Uso básico:
 *   static Joystick joystick;
 *   joystick_init(&joystick);    // com a manopla solta, para calibrar o centro
 *
 *   // a cada JOYSTICK_TICK_MS (ex.: interrupção do Timer_A):
 *   action = joystick_update(&joystick);
 *   tetris_handle_action(&game, action);
 *   if (joystick_take_mode_event(&joystick)) {
 *       ... trocar dificuldade/fase ...
 *   }
 *
 * Quanto mais a manopla é inclinada, menor é o intervalo entre os movimentos
 * repetidos, então a peça anda mais rápido.
 */

/* Período em que joystick_update deve ser chamada. */
#define JOYSTICK_TICK_MS 10

/* Canais do A/D e bits das portas. */
#define JOYSTICK_X_INCH  INCH_4
#define JOYSTICK_X_BIT   BIT4
#define JOYSTICK_Y_INCH  INCH_0
#define JOYSTICK_Y_BIT   BIT0
#define JOYSTICK_ROTATE_BIT BIT1  /* P2.1 */
#define JOYSTICK_MODE_BIT   BIT3  /* P1.3 */

/* Troque para 1 se a manopla estiver montada invertida na caixa. */
#define JOYSTICK_INVERT_X 0
#define JOYSTICK_INVERT_Y 0

/* Desvio mínimo do centro (em contagens do A/D de 10 bits) para contar. */
#define JOYSTICK_DEADZONE 120
/* Desvio considerado inclinação máxima. */
#define JOYSTICK_FULL_SCALE 500

/* Intervalo entre repetições, em ticks: inclinação leve e máxima. */
#define JOYSTICK_SLOW_TICKS 30   /* 300 ms */
#define JOYSTICK_FAST_TICKS 4    /*  40 ms */

typedef struct {
    uint16_t center_x;
    uint16_t center_y;
    uint16_t x;               /* Última leitura do A/D. */
    uint16_t y;
    uint8_t repeat_x;         /* Ticks até a próxima repetição. */
    uint8_t repeat_y;
    int8_t last_dir_x;        /* -1 esquerda, 0 centro, 1 direita. */
    int8_t last_dir_y;        /* 0 centro, 1 para baixo. */
    uint8_t rotate_history;   /* Últimas 8 amostras da chave (1 = apertada). */
    uint8_t mode_history;
    uint8_t rotate_pressed;   /* Estado estável depois do debounce. */
    uint8_t mode_pressed;
    uint8_t rotate_event;     /* 1 quando a chave acabou de ser apertada. */
    uint8_t mode_event;
} Joystick;

/* Faz uma conversão no canal indicado e espera o resultado. */
static inline uint16_t joystick_read_adc(uint16_t inch)
{
    ADC10CTL0 &= ~ENC;
    ADC10CTL1 = inch | ADC10SSEL_0 | ADC10DIV_0;
    ADC10CTL0 |= ENC | ADC10SC;
    while (ADC10CTL1 & ADC10BUSY) {
    }
    return ADC10MEM;
}

/*
 * Configura o A/D e as chaves e calibra o centro da manopla. Chame com a
 * manopla solta.
 */
static inline void joystick_init(Joystick *js)
{
    int i;
    uint16_t sum_x = 0;
    uint16_t sum_y = 0;

    /* Entradas analógicas. */
    ADC10CTL0 = SREF_0 | ADC10SHT_2 | ADC10ON;
    ADC10AE0 |= JOYSTICK_X_BIT | JOYSTICK_Y_BIT;

    /* Chaves como entrada com pull-up interno; apertada lê 0. */
    P1DIR &= ~JOYSTICK_MODE_BIT;
    P1REN |= JOYSTICK_MODE_BIT;
    P1OUT |= JOYSTICK_MODE_BIT;
    P2DIR &= ~JOYSTICK_ROTATE_BIT;
    P2REN |= JOYSTICK_ROTATE_BIT;
    P2OUT |= JOYSTICK_ROTATE_BIT;

    /* Média de 8 leituras como centro (8 * 1023 cabe em 16 bits). */
    for (i = 0; i < 8; i++) {
        sum_x += joystick_read_adc(JOYSTICK_X_INCH);
        sum_y += joystick_read_adc(JOYSTICK_Y_INCH);
    }
    js->center_x = sum_x / 8;
    js->center_y = sum_y / 8;
    js->x = js->center_x;
    js->y = js->center_y;
    js->repeat_x = 0;
    js->repeat_y = 0;
    js->last_dir_x = 0;
    js->last_dir_y = 0;
    js->rotate_history = 0;
    js->mode_history = 0;
    js->rotate_pressed = 0;
    js->mode_pressed = 0;
    js->rotate_event = 0;
    js->mode_event = 0;
}

/*
 * Debounce por registrador de deslocamento: o estado só muda depois de 8
 * amostras iguais seguidas (80 ms com tick de 10 ms). Retorna 1 na borda de
 * aperto.
 */
static inline uint8_t joystick_debounce(
    uint8_t *history,
    uint8_t *pressed,
    uint8_t raw_pressed)
{
    *history = (uint8_t)((*history << 1) | (raw_pressed ? 1u : 0u));

    if (*history == 0xFF && !*pressed) {
        *pressed = 1;
        return 1;
    }
    if (*history == 0x00) {
        *pressed = 0;
    }
    return 0;
}

/*
 * Converte o desvio do centro em direção (-1, 0, 1) e em intervalo de
 * repetição: quanto maior o desvio, menor o intervalo.
 */
static inline int8_t joystick_axis(
    uint16_t value,
    uint16_t center,
    uint8_t *interval)
{
    int16_t offset = (int16_t)value - (int16_t)center;
    uint16_t magnitude = (uint16_t)(offset < 0 ? -offset : offset);
    uint16_t span = JOYSTICK_FULL_SCALE - JOYSTICK_DEADZONE;
    uint16_t over;

    if (magnitude < JOYSTICK_DEADZONE) {
        *interval = 0;
        return 0;
    }

    over = magnitude - JOYSTICK_DEADZONE;
    if (over > span) {
        over = span;
    }
    /* over * 26 <= 380 * 26 = 9880, cabe em 16 bits. */
    *interval = (uint8_t)(JOYSTICK_SLOW_TICKS -
        (over * (JOYSTICK_SLOW_TICKS - JOYSTICK_FAST_TICKS)) / span);

    return offset < 0 ? -1 : 1;
}

/*
 * Repete o movimento enquanto o eixo fica na mesma direção. Ao sair do centro
 * a primeira ação é imediata. Retorna 1 quando é hora de mover.
 */
static inline uint8_t joystick_repeat(
    int8_t dir,
    int8_t *last_dir,
    uint8_t *countdown,
    uint8_t interval)
{
    if (dir == 0) {
        *last_dir = 0;
        *countdown = 0;
        return 0;
    }

    if (dir != *last_dir) {
        *last_dir = dir;
        *countdown = interval;
        return 1;
    }

    if (*countdown > interval) {
        /* A manopla foi mais inclinada: acelera sem esperar o resto. */
        *countdown = interval;
    }
    if (*countdown > 0) {
        (*countdown)--;
    }
    if (*countdown == 0) {
        *countdown = interval;
        return 1;
    }
    return 0;
}

/*
 * Lê a manopla e as chaves; chame a cada JOYSTICK_TICK_MS. Retorna no máximo
 * uma ação por chamada, com prioridade: rotação, lateral, descida.
 */
static inline TetrisAction joystick_update(Joystick *js)
{
    uint8_t interval_x;
    uint8_t interval_y;
    int8_t dir_x;
    int8_t dir_y;
    uint8_t move_x;
    uint8_t move_y;

    if (joystick_debounce(&js->rotate_history, &js->rotate_pressed,
                          !(P2IN & JOYSTICK_ROTATE_BIT))) {
        js->rotate_event = 1;
    }
    if (joystick_debounce(&js->mode_history, &js->mode_pressed,
                          !(P1IN & JOYSTICK_MODE_BIT))) {
        js->mode_event = 1;
    }

    js->x = joystick_read_adc(JOYSTICK_X_INCH);
    js->y = joystick_read_adc(JOYSTICK_Y_INCH);

    dir_x = joystick_axis(js->x, js->center_x, &interval_x);
    dir_y = joystick_axis(js->y, js->center_y, &interval_y);
#if JOYSTICK_INVERT_X
    dir_x = (int8_t)-dir_x;
#endif
#if JOYSTICK_INVERT_Y
    dir_y = (int8_t)-dir_y;
#endif
    /* Para cima não faz nada no Tetris; só para baixo acelera a queda. */
    if (dir_y < 0) {
        dir_y = 0;
    }

    move_x = joystick_repeat(dir_x, &js->last_dir_x, &js->repeat_x, interval_x);
    move_y = joystick_repeat(dir_y, &js->last_dir_y, &js->repeat_y, interval_y);

    if (js->rotate_event) {
        js->rotate_event = 0;
        return TETRIS_ACTION_ROTATE;
    }
    if (move_x) {
        return dir_x < 0 ? TETRIS_ACTION_LEFT : TETRIS_ACTION_RIGHT;
    }
    if (move_y) {
        return TETRIS_ACTION_SOFT_DROP;
    }
    return TETRIS_ACTION_NONE;
}

/* Retorna 1 uma única vez para cada aperto da chave S2. */
static inline uint8_t joystick_take_mode_event(Joystick *js)
{
    uint8_t event = js->mode_event;
    js->mode_event = 0;
    return event;
}

#endif
