/*
 * common.c
 *
 * Created: 7/21/2018 11:25:03 AM
 *  Author: A41450
 */ 
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <util/utils.h>
#include <util/crc.h>
#include <util/logging.h>
#include <compiler.h>
#include <hal_delay.h>
#include "io.h"
#include "bus.h"
#include "i2c.h"

typedef struct {
    BUS_TYPE_T mode;
    bus_interface_t interface;
    func_bus_listener_cb_t listens[BUS_TYPE_SUM];
} bus_controller_t;

bus_controller_t g_bus = { .mode = BUS_INVALID };

extern bus_interface_t i2c_interface;
#ifdef CONFIG_DIGITIZER_OBP
extern bus_interface_t i2c_sim_interface;
#endif

bus_interface_t *g_bus_list[BUS_TYPE_SUM] = {
    //BUS_I2C
    &i2c_interface,
#ifdef CONFIG_DIGITIZER_OBP
    &i2c_sim_interface,
#endif
#ifdef CONFIG_U5030_SPI
    //BUS_SPI50
    &spi50_interface,
    //BUS_SPI51
    &spi51_interface,
#endif
};

int8_t bus_attach(BUS_TYPE_T id)
{
    bus_controller_t *bc = &g_bus;
    if (VALID_BUS_MODE(bc->mode)) {
        return ERR_ABORTED;
    }

    DBG_INFO(DEBUG_NONE, "<Bus> attach bus type %d \r", id);

    if (VALID_BUS_MODE(id)) {
        memcpy(&bc->interface, g_bus_list[id], sizeof(bc->interface));
        bc->mode = id;
        
        DBG_INFO(DEBUG_INIT, "<Bus> attach [%d]\r", bc->mode);

        return ERR_NONE;
    }

    return ERR_INVALID_ARG;
}

void bus_detach(void)
{
    bus_controller_t *bc = &g_bus;

    DBG_INFO(DEBUG_NONE, "<Bus> Detach\r");
    bc->mode = BUS_INVALID;
    
    memset(&bc->interface, 0, sizeof(bc->interface));
}

int8_t bus_run(i2c_baud_t baud, uint8_t addr)
{
    bus_controller_t *bc = &g_bus;
    bus_interface_t *intf;

    DBG_INFO(DEBUG_INIT, "<Bus> Run\r");

    if (!VALID_BUS_MODE(bc->mode)) {
        return ERR_NOT_READY;
    }

    intf = &bc->interface;
    if (!intf->cb_init) {
        return ERR_IO;
    }

    return intf->cb_init(intf->dbc, intf->sercom, baud, addr);
}

int8_t bus_stop(void)
{
    bus_controller_t *bc = &g_bus;
    bus_interface_t *intf;

    DBG_INFO(DEBUG_INIT, "<Bus> Stop\r");

    if (!VALID_BUS_MODE(bc->mode)) {
        return ERR_NOT_READY;
    }

    intf = &bc->interface;

    if (intf->cb_deinit) {
        intf->cb_deinit(intf->dbc);
    }

    return ERR_NONE;
}

void bus_register_listener(BUS_TYPE_T id, func_bus_listener_cb_t fn_listen)
{
    bus_controller_t *bc = &g_bus;

    if (!VALID_BUS_MODE(id)) {
        return;
    }

    bc->listens[id] = fn_listen;
}

int8_t bus_init(BUS_TYPE_T id, i2c_baud_t baud, uint8_t addr)
{
    int8_t result;

    DBG_INFO(DEBUG_INIT, "<Bus> Init\r");

    result = bus_attach(id);
    if (result != ERR_NONE) {
        DBG_INFO(ERROR_BUS, "<Bus> attach failed %d\r", result);
        return result;
    }

    result = bus_run(baud, addr);
    if (result != ERR_NONE) {
        DBG_INFO(ERROR_BUS, "<Bus> run failed %d\r", result);
        bus_detach();
        return result;
    }
    
    return result;
}

void *bus_initialize(BUS_TYPE_T id, i2c_baud_t baud, uint8_t addr)
{
    bus_controller_t *bc = &g_bus;
    int8_t result;
    
    DBG_INFO(DEBUG_INIT, "<Bus> Initialize baud %d, addr %X\r", baud, addr);

    result = bus_init(id, baud, addr);
    if (result != ERR_NONE) {
        return NULL;
    }

    return &bc->interface;
}

void bus_deinit(void)
{
    DBG_INFO(DEBUG_INIT, "<Bus> Deinit\r");

    bus_stop();

    bus_detach();
}