/*
 * common.h
 *
 * Created: 7/21/2018 5:19:22 PM
 *  Author: A41450
 */ 

#ifndef PROTOCOL_IO_H_
#define PROTOCOL_IO_H_
#include <stdbool.h>
#include "hw/board_gpio.h"

typedef bool (*func_line_active_cb_t)(void);

void ioInit(void);

#endif