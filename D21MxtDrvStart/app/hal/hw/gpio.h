/*
 * gpio.h
 *
 * Created: 12/2/2022 9:32:29 AM
 *  Author: A41450
 */ 


#ifndef GPIO_H_
#define GPIO_H_

#include <hal_gpio.h>


typedef enum gpio_pull_mode PORT_PULL_MODE_t;
typedef enum gpio_direction PORT_DIR_t;

void gpio_set_pin_pull(const uint8_t port, const uint8_t pin, const PORT_PULL_MODE_t pull_mode);
void gpio_set_pin_dir(const uint8_t port, const uint8_t pin, const PORT_DIR_t dir);
void gpio_set_pin(const uint8_t port, const uint8_t pin, const bool level);
bool gpio_get_pin(const uint8_t port, const uint8_t pin);

#endif /* GPIO_H_ */