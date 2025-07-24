#include <util/utils.h>
#include <hal_delay.h>
#include "board_gpio.h"

typedef struct {
    uint8_t port;
    uint8_t pin;
    enum gpio_direction dir;
    bool level;
    uint8_t delay;
} port_pin_t;

static port_pin_t g_board_ports_list[NUM_FUNCTION_GPIOS] = {

    // GP_RST_LO
    { .port = GPIO_PORTB, .pin = 13, .dir = GPIO_DIRECTION_OUT, .level = false },    

    // GP_CHG
    { .port = GPIO_PORTB, .pin = 14, .dir = GPIO_DIRECTION_IN, .level = true },

    // GP_SHIFT: Extension board Shift controller, High enabled
    { .port = GPIO_PORTB, .pin = 12, .dir = GPIO_DIRECTION_OUT, .level = true },

    // GP_3V3_EN: VDD 3v3
    { .port = GPIO_PORTA, .pin = 8, .dir = GPIO_DIRECTION_OUT, .level = true, .delay = 20 },

    // GP_5V_EN: VDD 5v charge pumper
    { .port = GPIO_PORTB, .pin = 0, .dir = GPIO_DIRECTION_OUT, .level = true, .delay = 20 },
    
    // GP_RST
    { .port = GPIO_PORTB, .pin = 13, .dir = GPIO_DIRECTION_OUT, .level = true, .delay = 200 },

    // FN_SDA
    { .port = GPIO_PORTA, .pin = 16, .dir = GPIO_DIRECTION_IN, .level = false },

    // FN_SCL
    { .port = GPIO_PORTA, .pin = 17, .dir = GPIO_DIRECTION_IN, .level = false },

};

#define BOARD_GP_i(_I) g_board_ports_list[(_I)]
#define BOARD_GP_ni(_ID, _N)  (((BOARD_GP_i(_ID))._N))
#define NUM_GPIO_LIST  NUM_FUNCTION_GPIOS// ARRAY_SIZE(g_board_ports_list)
#define VALID_PORT(_p) (((_p) != GPIO_NULL) && ((_p) < NUM_GPIOS))

void board_set_gpio_level(BOARD_GPIO_T bio, PORT_DIR_t dir, bool level)
{
    uint8_t port;
    uint8_t pin;

    if (bio >= NUM_FUNCTION_GPIOS) {
        return;
    }

    port = BOARD_GP_ni(bio, port);
    pin = BOARD_GP_ni(bio, pin);

    if (VALID_PORT(port)) {
        gpio_set_pin_dir(port, pin, dir);

        if (GPIO_DIRECTION_IN == dir) {
            gpio_set_pin_pull(port, pin, level ? GPIO_PULL_UP: GPIO_PULL_OFF);
        } else {
            gpio_set_pin(port, pin, level);
        }
    }
}

bool board_get_gpio_level(BOARD_GPIO_T bio)
{
    uint8_t port, pin;
    bool level = false;

    if (bio >= NUM_FUNCTION_GPIOS) {
        return false;
    }

    port = BOARD_GP_ni(bio, port);
    pin = BOARD_GP_ni(bio, pin);

    if (VALID_PORT(port)) {
        level = gpio_get_pin(port, pin);
    }

    return level;
}

void board_gpios_init(void)
{
    PORT_DIR_t dir;
    bool level;
    uint8_t delay;
    uint8_t i;

    for ( i = 0; i < NUM_GPIO_LIST; i++ ) {
        dir = BOARD_GP_ni(i, dir);
        level = BOARD_GP_ni(i, level);
        delay = BOARD_GP_ni(i, delay);

        board_set_gpio_level(i, dir, level);

        if (delay) {
            delay_ms(delay);
        }
    }
}