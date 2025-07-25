/*
 * board_i2c.h
 *
 * Created: 7/3/2018 9:56:17 AM
 *  Author: A41450
 */ 


#ifndef BOARD_I2C_H_
#define BOARD_I2C_H_

#include <util/err_codes.h>
#include <hal_i2c_m_sync.h>

typedef struct{
    uint8_t flag;
    uint8_t addr;
    void *hw;
	void *port;
} i2c_host_t;

typedef struct /*_i2c_m_msg */ {
	uint16_t          addr;
	volatile uint16_t flag;
	int32_t           len;
	void *         buf;
} i2c_msg_t;

int8_t iic_board_init(void *dbc, void *hw, uint8_t baud, uint8_t addr);
void iic_board_deinit(void *dbc);
int8_t iic_board_write(void *dbc, const uint8_t *buf, uint16_t length);
int8_t iic_board_reg_write(void *dbc, uint16_t reg, const uint8_t *buf, uint16_t length);
int8_t iic_board_read(void *dbc, uint8_t *buf, uint16_t length);
int8_t iic_board_trans(void *dbc, i2c_msg_t *msg, uint8_t count);
void iic_board_set_address(void *dbc, uint8_t addr);
uint8_t iic_board_get_address(void *dbc);
void iic_board_error(void *dbc);

#endif /* BOARD_I2C_H_ */