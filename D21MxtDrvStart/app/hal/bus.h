/*
 * common.h
 *
 * Created: 7/21/2018 5:19:22 PM
 *  Author: A41450
 */ 

#ifndef PROTOCOL_BUS_H_
#define PROTOCOL_BUS_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <util/err_codes.h>

#define MAX_TRANSFER_SIZE_ONCE  128

typedef struct command_cache{
#define CONF_CMD_DATA_MAXSIZE 15
    uint8_t data[CONF_CMD_DATA_MAXSIZE];
}command_cache_t;

typedef struct transfer_data{
    command_cache_t ccache;
}transfer_data_t;

typedef int8_t (*func_bus_init_t)(void *dbc, void *hw, uint8_t baud, uint8_t addr);
typedef void (*func_bus_deinit_t)(void *dbc);
typedef int8_t (*func_bus_write_t)(void *dbc, const uint8_t *const buf, const uint16_t length);
typedef int8_t (*func_bus_read_t)(void *dbc, uint8_t *const buf, const uint16_t length);
typedef int8_t (*func_bus_xfer_t)(void *dbc, void *msg, uint8_t count);
typedef int8_t (*func_bus_ping_t)(void *dbc, uint8_t addr);
typedef void (*func_bus_set_address_t)(void *dbc, uint8_t addr);
typedef uint8_t (*func_bus_get_address_t)(void *dbc);
typedef uint16_t (*func_bus_trans_size_t)(void *dbc, uint16_t size);
typedef uint16_t (*func_bus_handle_err_t)(void *dbc);
typedef void (*func_bus_listener_cb_t)(void *msg);

typedef void (*func_set_chg_pin_t)(void *dbc, /* BOARD_GPIO_T*/uint8_t bio, bool active_level);
typedef bool (*func_get_chg_active_t)(void *dbc);

typedef struct bus_interface {
    uint8_t id;
    func_bus_init_t cb_init;
    func_bus_deinit_t cb_deinit;
    func_bus_xfer_t cb_xfer;
    func_bus_ping_t cb_ping;
    func_bus_get_address_t cb_get_addr;
    func_bus_trans_size_t cb_trans_size;
    func_set_chg_pin_t cb_set_chg;
    func_get_chg_active_t cb_get_chg_active;

    void *sercom;   //Hw Sercom

    void *dbc;  //Point to the device bus controller handle

} bus_interface_t;

typedef enum BUS_TYPE { 
    BUS_I2C, 
#ifdef CONFIG_DIGITIZER_OBP
    BUS_I2C_SIM, 
#endif
    /* BUS_SPI50, BUS_SPI51,*/ 
    BUS_TYPE_SUM, 
    BUS_INVALID = BUS_TYPE_SUM } BUS_TYPE_T;
#define VALID_BUS_MODE(_t) ((_t) < BUS_TYPE_SUM)

typedef uint8_t i2c_baud_t;
void *bus_initialize(BUS_TYPE_T id, i2c_baud_t baud, uint8_t addr);
void bus_register_listener(BUS_TYPE_T id, func_bus_listener_cb_t fn_listen);
int8_t bus_init(BUS_TYPE_T id, i2c_baud_t baud, uint8_t addr);
void bus_deinit(void);
bool bus_waiting_state(uint8_t delay_us, bool active);

#endif