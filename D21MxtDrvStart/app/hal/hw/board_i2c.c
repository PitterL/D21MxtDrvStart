/*
 * board.c
 *
 * Created: 7/3/2018 9:55:53 AM
 *  Author: A41450
 */ 

#include <string.h>
#include <compiler.h>
#include <util/logging.h>
#include <util/types.h>
#include <driver_init.h>

#include "board_i2c.h"
typedef int32_t i2c_error_t;

enum { FLAG_BUS_INIT,  FLAG_BUS_EN };

struct i2c_m_sync_desc I2C_0;

int8_t iic_board_init(void *dbc, void *hw, uint8_t baud, uint8_t addr)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;
    // const i2c_host_interface_t *host = ihc->host;

    if (!ihc || !hw) {
        return ERR_IO;
    }

    DBG_INFO(DEBUG_INIT, "<IIC> Board Init: baud %d, addr %02X, flag %02X\r", baud, addr, ihc->flag);
    if (TEST_BIT(ihc->flag, FLAG_BUS_INIT)) {
        return ERR_BAD_FRQ;
    }

    switch ((uint32_t)hw) {
        case (uint32_t)SERCOM0:
        case (uint32_t)SERCOM1:
        default:
            ;
    }

    ihc->hw = &I2C_0;
    ihc->port = hw;
    ihc->addr = addr;

    I2C_0_init(&I2C_0, hw);

    SET_BIT(ihc->flag, FLAG_BUS_INIT);

    return ERR_NONE;
}

void iic_board_deinit(void *dbc)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;

    DBG_INFO(DEBUG_INIT, "<IIC> IIC Board Deinit\r");

    if (!ihc) {
        return;
    }

    if (TEST_BIT(ihc->flag, FLAG_BUS_INIT)) {
        I2C_0_deinit(&I2C_0);
        CLR_BIT(ihc->flag, FLAG_BUS_INIT);
    }
}

/**
 * \brief I/O write interface
 */


int8_t iic_board_trans(void *dbc, i2c_msg_t *msg, uint8_t count)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;
    // struct io_descriptor *io;
    i2c_error_t result = 0;
    int8_t i;

    if (!ihc) {
        return ERR_IO;
    }

    if (!msg || !count) {
        return ERR_BAD_DATA;
    }

    if (!TEST_BIT(ihc->flag, FLAG_BUS_EN)) {
        if (ERR_NONE == i2c_m_sync_enable(ihc->hw)) {
            SET_BIT(ihc->flag, FLAG_BUS_EN);
        }
    }

    // Set slave addr if not included in message data
	if (!msg->addr) {
		msg->addr = ihc->addr;
	}
	
    // Transfer data package
    result = i2c_m_sync_transfer(ihc->hw, (struct _i2c_m_msg *)msg, count);
    if (0 != result) {
        DBG_INFO(ERROR_HW, "<IIC> I2C Failed (addr %02X, count %d, result %d)\r",  msg->addr, count, result);
    } else {
        DBG(DEBUG_HW, "<IIC> I2C Transfer %d (addr %02X, flag %02X) result %d:\r\n", msg->buf, msg->len, "%02X ", i, msg->addr, msg->flag, result);
    }

    if (0 == result) {
        return ERR_NONE;
    } else {
        i2c_m_sync_disable(ihc->hw);
        CLR_BIT(ihc->flag, FLAG_BUS_EN);
    
        if (I2C_ERR_BUSY == result) {
            return ERR_NOT_READY;
        } else if (I2C_ERR_BAD_ADDRESS == result) {
            return ERR_BAD_ADDRESS;
        } else if (I2C_ERR_BUS == result) {
            iic_board_error(dbc);
            return ERR_IO;
        } else {
            return ERR_BAD_DATA;
        }
    }
}

void iic_board_error(void *dbc)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;

    DBG_INFO(ERROR_HW, "<IIC> IIC Error Called\r");

    CLR_BIT(ihc->flag, FLAG_BUS_INIT);

    I2C_0_deinit(ihc->hw);
    I2C_0_init(ihc->hw, ihc->port);

    SET_BIT(ihc->flag, FLAG_BUS_INIT);

    i2c_m_sync_disable(ihc->hw);
    CLR_BIT(ihc->flag, FLAG_BUS_EN);
}

void iic_board_set_address(void *dbc, uint8_t addr)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;

    ihc->addr = addr;
}
uint8_t iic_board_get_address(void *dbc)
{
    i2c_host_t *ihc = (i2c_host_t *)dbc;

    return ihc->addr;
}