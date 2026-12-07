#include <msp430.h>
#include <stdint.h>

#define CS_PIN BIT4
#define MIRROR_COLS 0

void init_spi(void)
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
	BCSCTL3 = XCAP0 + XCAP1;

	while(BCSCTL3 & LFXT1OF);

	__enable_interrupt();
}

int main(void)
{
	init_ucon();
	init_spi();
	max_send(2, 0b10100101, 0b011111111);
}
