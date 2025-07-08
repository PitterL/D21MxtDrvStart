/*
 * gpio.c
 *
 * Created: 12/2/2022 9:32:18 AM
 *  Author: A41450
 */ 

#include "gpio.h"

void gpio_set_pin_pull(const uint8_t port, const uint8_t pin, const PORT_PULL_MODE_t pull_mode)
{
	_gpio_set_pin_pull_mode(port, pin, pull_mode);
}

void gpio_set_pin_dir(const uint8_t port, const uint8_t pin, const PORT_DIR_t dir)
{
	_gpio_set_direction(port, 1 << pin, dir);
}

void gpio_set_pin(const uint8_t port, const uint8_t pin, const bool level)
{
	_gpio_set_level(port, 1 << pin, level);
}

bool gpio_get_pin(const uint8_t port, const uint8_t pin)
{
	return ((_gpio_get_level(port) >> pin) & 0x1) ? true: false;
}

