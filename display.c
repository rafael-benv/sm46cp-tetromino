#include <msp430.h>
#include <stdint.h>
#include "display.h"

#define CS_PIN BIT4
#define MIRROR_COLS 0

void spi_init(void)
{
    P1DIR |= CS_PIN;
    P1OUT |= CS_PIN;

    P1SEL  |= BIT5 | BIT7;
    P1SEL2 |= BIT5 | BIT7;

    UCB0CTL1 = UCSWRST;
    UCB0CTL0 = UCCKPH | UCMSB | UCMST | UCSYNC;
    UCB0CTL1 |= UCSSEL_2;
    UCB0BR0 = 4;
    UCB0BR1 = 0;
    UCB0CTL1 &= ~UCSWRST;
}

static void spi_byte(uint8_t b)
{
    while (!(IFG2 & UCB0TXIFG));
    UCB0TXBUF = b;
}

static void max_send(uint8_t reg, uint8_t second_data, uint8_t first_data)
{
    P1OUT &= ~CS_PIN;
    spi_byte(reg);
    spi_byte(second_data);
    spi_byte(reg);
    spi_byte(first_data);
    while (UCB0STAT & UCBUSY);
    P1OUT |= CS_PIN;
}

void max_init(void)
{
    uint8_t r;

    max_send(0x0F, 0x00, 0x00);
    max_send(0x0C, 0x00, 0x00);
    max_send(0x09, 0x00, 0x00);
    max_send(0x0B, 0x07, 0x07);
    max_send(0x0A, 0x03, 0x03);
    for (r = 1; r <= 8; r++) max_send(r, 0x00, 0x00);
    max_send(0x0C, 0x01, 0x01);
}

#if MIRROR_COLS
static uint8_t reverse8(uint8_t v)
{
    v = (uint8_t)(((v & 0xF0) >> 4) | ((v & 0x0F) << 4));
    v = (uint8_t)(((v & 0xCC) >> 2) | ((v & 0x33) << 2));
    v = (uint8_t)(((v & 0xAA) >> 1) | ((v & 0x55) << 1));
    return v;
}
#endif

void display_update(const TetrisGame *g)
{
    uint8_t frame[16];
    uint8_t r;

    for (r = 0; r < 16; r++) frame[r] = g->board[r];

    for (r = 0; r < 4; r++) {
        int row = g->cursor_y + r;
        if (row >= 0 && row < 16) frame[row] |= g->current_piece.p[r];
    }

    for (r = 0; r < 8; r++) {
        uint8_t first_row = frame[r];
        uint8_t second_row = frame[8 + r];
#if MIRROR_COLS
        first_row = reverse8(first_row);
        second_row = reverse8(second_row);
#endif
        max_send((uint8_t)(r + 1), second_row, first_row);
    }
}
