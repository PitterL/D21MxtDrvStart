/*
 * common.h
 *
 * Created: 10/25/2019 5:19:22 PM
 *  Author: A41450
 */ 

#ifndef BUS_I2C_H_
#define BUS_I2C_H_

#include <util/err_codes.h>
#include "hw/board_i2c.h"

#define MAX_IIC_PACKAGE_LENGTH 255

//Below value should match protocol
enum {RESULT_I2C_OK, RESULT_I2C_NAK_WRITE, RESULT_I2C_NAK_ADDR, RESULT_I2C_NAK_READ, RESULT_I2C_OK_WITHOUT_R};

int8_t iic_bus_xfer_data(void *dbc, i2c_msg_t *msg, uint8_t count);
int8_t iic_bus_ping(void *dbc, uint8_t addr);

#endif