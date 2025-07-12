/*
 * board.h
 *
 * Created: 7/3/2018 9:56:17 AM
 *  Author: Pitter Liao
 */ 


#ifndef BOARD_GPIO_H_
#define BOARD_GPIO_H_

#include <util/err_codes.h>
#include "gpio.h"

enum { GP_RST_LO, GP_CHG, GP_SHIFT, GP_3V3_EN, GP_5V_EN, GP_RST, NUM_BOARD_GPIOS };
enum { FN_SDA = NUM_BOARD_GPIOS, FN_SCL, NUM_FUNCTION_GPIOS, GP_FN_INVALID = NUM_FUNCTION_GPIOS };
typedef uint8_t BOARD_GPIO_T, FUNCTION_GPIO_T;

void board_set_gpio_level(BOARD_GPIO_T bio, PORT_DIR_t dir, bool level);
bool board_get_gpio_level(BOARD_GPIO_T bio);
void board_gpios_init(void);

#endif