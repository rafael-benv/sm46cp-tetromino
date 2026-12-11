#include <msp430.h>
#include <stdint.h>
#include <stdlib.h>

// ----------------------------------------------
// DISPLAY
// ----------------------------------------------

void init_spi(void)
{
    P2DIR |= BIT4;
    P2OUT |= BIT4;

    P1SEL  |= BIT5 | BIT7;
    P1SEL2 |= BIT5 | BIT7;

    UCB0CTL1 = UCSWRST;
    UCB0CTL0 = UCCKPH | UCMSB | UCMST | UCSYNC;
    UCB0CTL1 |= UCSSEL1;
    UCB0BR0 = 4;
    UCB0BR1 = 0;
    UCB0CTL1 &= ~UCSWRST;
}

static void spi_byte(uint8_t b)
{
    while (!(IFG2 & UCB0TXIFG));
    UCB0TXBUF = b;
}

// Usa instrucoes de bits para inverted um numbero binario de lado
// 0b00000001 vira 0b10000000 por exemplo
//   (0x01)   vira    (0x80)
static uint8_t reverse8(uint8_t v)
{
    v = (uint8_t)(((v & 0xF0) >> 4) | ((v & 0x0F) << 4));
    v = (uint8_t)(((v & 0xCC) >> 2) | ((v & 0x33) << 2));
    v = (uint8_t)(((v & 0xAA) >> 1) | ((v & 0x55) << 1));
    return v;
}

static void max_send(uint8_t reg, uint8_t second_data, uint8_t first_data)
{
    P2OUT &= ~BIT4;
    spi_byte(reg);
    spi_byte(second_data);
    spi_byte(reg);
    spi_byte(first_data);
    while (UCB0STAT & UCBUSY);
    P2OUT |= BIT4;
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

// Funcao para desenhar a matriz do codigo na matriz de leds
// i + 1 porque deve comecar no registrador 0x01 da matriz de leds, e vai ate o 0x08
// arr[15 - i] porque o primeiro dado vai para o modulo de cima, e a ordem comeca em 15 e desce
// reverse8(arr[i]) porque o segundo dado fica no modulo debaixo, e a ordem comeca em 0
void max_update(uint8_t *arr)
{
    uint8_t i;
    for (i = 0; i < 8; i++) {
        max_send((i + 1), arr[15 - i], reverse8(arr[i]));
    }
}

// ----------------------------------------------
// JOYSTICK
// ----------------------------------------------
volatile unsigned int vertical = 0, horizontal = 0;
volatile int adc_data[2];
void init_ADC10(void)
{
	ADC10CTL0 &= ~ENC;
    ADC10CTL0 = ADC10SHT_3 | MSC | ADC10ON | ADC10IE;
    ADC10CTL1 = INCH_1 | CONSEQ0;
    ADC10AE0 = BIT1 | BIT0;
    ADC10DTC0 = 0x00;
    ADC10DTC1 = 2;
    ADC10SA = (uint16_t)adc_data;
    ADC10CTL0 |= ENC | ADC10SC;
}

#pragma vector=ADC10_VECTOR
__interrupt void RTI_ADC10(void){
    vertical = adc_data[0];

    horizontal = adc_data[1];

    ADC10SA = (uint16_t)adc_data;
}

// ----------------------------------------------
// TETRIS
// ----------------------------------------------

// -------------------- Peças -------------------

typedef struct piece {
    uint8_t p[4];
} Piece;

Piece tetrominos[] = {
    {
        0b00000010,
        0b00000010,
        0b00000010,
        0b00000010
    },
    {
        0b00000000,
        0b00000110,
        0b00000110,
        0b00000000
    },
    {
        0b00000000,
        0b00000010,
        0b00000111,
        0b00000000
    },
    {
        0b00000000,
        0b00000011,
        0b00000110,
        0b00000000
    },
    {
        0b00000000,
        0b00000110,
        0b00000011,
        0b00000000
    },
    {
        0b00000000,
        0b00000001,
        0b00000111,
        0b00000000
    },
    {
        0b00000000,
        0b00000100,
        0b00000111,
        0b00000000
    },
};

// -------------------- Jogo -------------------

#define HEIGHT 16
#define WIDTH  8

Piece curr_piece;

uint8_t board[HEIGHT] = {0};

uint8_t cursor_x = 3;
uint8_t cursor_y = 14;

unsigned int score = 0;

void get_next_piece(void)
{
    curr_piece = tetrominos[rand() % 7];
}

void rotate_piece(void)
{
    Piece buf = {0};
    uint8_t i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            uint8_t bit = (curr_piece.p[j] >> i) & 0x01;
            buf.p[i] |= bit << (3 - j);        
        }
    }
    curr_piece = buf;
}

uint8_t detect_collision(int8_t x, int8_t y) {
    uint8_t i;
    uint16_t row;
    for (i = 0; i < 4; i++) {
        if (curr_piece.p[i] == 0x00) continue;

        if ((y + 1 - i) < 0 || (y + 1 - i) >= HEIGHT) return 2;

        row = (uint16_t)curr_piece.p[i];
        row = (x >= 0) ? (row << x) : (row >> -x);

        if ((row & 0x0001) || (row & 0xFE00)) return 1;
        if (board[y + 1 - i] & (uint8_t)(row >> 1)) return 2;
    }
    return 0;
}

// Essa funcao desce o cursor e
void update_cursor(void)
{
    uint8_t ret = detect_collision(cursor_x, cursor_y - 1);
    if (ret == 0) cursor_y--;
    if (ret == 2) {
        board[cursor_y + 1] |= (curr_piece.p[0] << cursor_x) >> 1;
        board[cursor_y - 0] |= (curr_piece.p[1] << cursor_x) >> 1;
        board[cursor_y - 1] |= (curr_piece.p[2] << cursor_x) >> 1;
        board[cursor_y - 2] |= (curr_piece.p[3] << cursor_x) >> 1;
        get_next_piece();
        cursor_x = 3;
        cursor_y = 14;
    }
}

void clear_lines(void) {
    uint8_t i, j;
    for (i = 0; i < 16; i++) {
        if (board[i] == 0xFF) {
            for (j = i; j < 16 - 1; j++) {
                board[j] = board[j + 1];
            }
            board[16 - 1] = 0x00;
            i--; 
        }
    }
}

void input(void)
{
    if (horizontal < 300 && detect_collision(cursor_x + 1, cursor_y) == 0) cursor_x++;
    if (horizontal > 900 && detect_collision(cursor_x - 1, cursor_y) == 0) cursor_x--;
    if (vertical < 500) rotate_piece();
    if (vertical > 800 && detect_collision(cursor_x, cursor_y - 1) == 0) cursor_y--;
}

void draw_tetris(void)
{
    board[cursor_y + 1] |= (curr_piece.p[0] << cursor_x) >> 1;
    board[cursor_y - 0] |= (curr_piece.p[1] << cursor_x) >> 1;
    board[cursor_y - 1] |= (curr_piece.p[2] << cursor_x) >> 1;
    board[cursor_y - 2] |= (curr_piece.p[3] << cursor_x) >> 1;
    max_update(board);
    board[cursor_y + 1] &= ~((curr_piece.p[0] << cursor_x) >> 1);
    board[cursor_y - 0] &= ~((curr_piece.p[1] << cursor_x) >> 1);
    board[cursor_y - 1] &= ~((curr_piece.p[2] << cursor_x) >> 1);
    board[cursor_y - 2] &= ~((curr_piece.p[3] << cursor_x) >> 1);
}

uint16_t sw_div = 0;
uint8_t  difficulty = 10;
void init_timer0()
{
	TA0CTL   = TASSEL1 | ID1 | ID0 | MC0;
	TA0CCR0  = 19999;
    TA0CCTL0 = CCIE;
}

#pragma vector=TIMER0_A0_VECTOR
__interrupt void rti_timer0_a0(void)
{
    ADC10CTL0 |= ENC | ADC10SC;
    input();
    draw_tetris();
    sw_div++;
    if (sw_div >= difficulty) {
        sw_div = 0;
        update_cursor();
    }
    clear_lines();
}

void init_timer1()
{
    TA1CTL   = TASSEL1 | ID1 | ID0;
	TA1CCR0  = 4999;
    TA1CCTL0 = CCIE;
}


#pragma vector=TIMER1_A0_VECTOR
__interrupt void rti_timer1_a0(void)
{
    TA1CTL &= ~MC0;
    if (~P1IN & BIT3) {
        if (difficulty > 5) difficulty -= 2;
    }
    
    P1IFG &= ~(BIT3);
    P1IE |= BIT3;
}

#pragma vector=PORT1_VECTOR
__interrupt void rti_port1(void)
{
	P1IE  &= ~(BIT3);

	TA1CTL |= MC0;
}

// ----------------------------------------------
// MICRO
// ----------------------------------------------

void init_pins(void)
{
    P1DIR &= ~(BIT3 | BIT1 | BIT0);
    P1OUT = 0x00;
    P1IE  |= BIT3;
    P1IFG = 0x00;

	P2DIR = 0xFF;
	P2OUT = 0x00;
}

void init_ucon(void)
{
	WDTCTL = WDTPW | WDTHOLD;

    /*
    MCLK -> 16 MHz
    SMCLK -> 2 MHz
    ACLK -> 32768 Hz
    */
	DCOCTL  = CALDCO_16MHZ;
	BCSCTL1 = CALBC1_16MHZ;
	BCSCTL2 = DIVS0 + DIVS1;

	//BCSCTL3 = XCAP0 + XCAP1;

	//while(BCSCTL3 & LFXT1OF);

	__enable_interrupt();
}

// ----------------------------------------------
// MAIN
// ----------------------------------------------

int main(void)
{
    init_pins();
	init_ucon();
	init_spi();
    init_ADC10();
    init_timer0();
    init_timer1();
    max_init();

    get_next_piece();
    do {
    } while (1);
}
