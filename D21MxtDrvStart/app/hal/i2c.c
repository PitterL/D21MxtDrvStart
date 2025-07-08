/*
 * common.c
 *
 * Created: 7/21/2018 11:25:03 AM
 *  Author: A41450
 */ 
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <util/logging.h>
#include "io.h"

#include "bus.h"
#include "i2c.h"

typedef struct{
    /* Host data bus controll hardware */
    i2c_host_t host;

    /* chg config */
    BOARD_GPIO_T chg_io;
    bool chg_level;
} iic_controller_t;

int8_t iic_bus_init(void *dbc, void *hw, uint8_t baud, uint8_t addr)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    return iic_board_init(&bc->host, hw, baud, addr);
}

void iic_bus_deinit(void *dbc)
{
     iic_controller_t *bc = (iic_controller_t *) dbc;
     
    return iic_board_deinit(&bc->host);
}

int8_t iic_bus_xfer_data(void *dbc, i2c_msg_t *msg, uint8_t count)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    if (!bc) {
        return ERR_IO;
    }

    return  iic_board_trans(&bc->host, msg, count);
}

/*
    Scan first i2c devices on bus
    @dbc: device bus controller handle
    return i2c device addr if get, else 0
*/
int8_t iic_bus_ping(void *dbc, uint8_t addr)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;
    uint8_t temp;
    int8_t ret;

    i2c_msg_t message = { 
        .buf = &temp, 
        .len = 1, 
        .addr = addr, 
        .flag = I2C_M_RD | I2C_M_STOP
	};

    if (!dbc) {
        return 0;
    }

    ret = iic_board_trans(&bc->host, &message, 1);

    DBG_INFO(DEBUG_INFO, "<iic> Ping 0x%02X result %d\r", addr, ret);

    if (ret == ERR_NONE) {
        return addr;
    }

    return 0;
}

/*
    Set i2c bus adddr
    @dbc: device bus controller handle
    @addr: 7bit I2C addr
*/
void iic_bus_set_addr(void *dbc, uint8_t addr)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    iic_board_set_address(&bc->host, addr);
}

/*
    Get i2c bus adddr
    @dbc: device bus controller handle
    @return: 7bit I2C addr
*/
uint8_t iic_bus_get_addr(void *dbc)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    return iic_board_get_address(&bc->host);
}

/*
    Get bus max transfer size
    @dbc: device bus controller handle
    return size supported
*/
uint16_t iic_bus_trans_size(void *dbc, uint16_t size)
{
    if (size > MAX_IIC_PACKAGE_LENGTH) {
        size = MAX_IIC_PACKAGE_LENGTH;
    }

    return size;
}

void iic_bus_set_chg_pin(void *dbc,/* BOARD_GPIO_T*/uint8_t bio, bool active_level)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    if (!bc) {
        return;
    }

    if (bio >= NUM_BOARD_GPIOS) {
        return;
    }

    bc->chg_io = bio;
    bc->chg_level = active_level;
}

bool iic_bus_get_chg_active(void *dbc)
{
    iic_controller_t *bc = (iic_controller_t *) dbc;

    if (!bc) {
        return false;
    }

    return (board_get_gpio_level(bc->chg_io) == bc->chg_level);
}

static iic_controller_t iic_bus_controller =
{
    .chg_io = GP_CHG,
    .chg_level = false,
};

bus_interface_t i2c_interface = {
    .id = BUS_I2C,
    .cb_init = iic_bus_init,
    .cb_deinit = iic_bus_deinit,
    .cb_xfer = (func_bus_xfer_t)iic_bus_xfer_data,
    .cb_ping = iic_bus_ping,
    .cb_get_addr = iic_bus_get_addr,
    .cb_trans_size = iic_bus_trans_size,
    .cb_set_chg = iic_bus_set_chg_pin,
    .cb_get_chg_active = iic_bus_get_chg_active,
    .sercom = SERCOM1,
    .dbc = &iic_bus_controller,
};

