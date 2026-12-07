#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include "tetris.h"

void spi_init(void);
void max_init(void);
void display_update(const TetrisGame *g);

#endif
