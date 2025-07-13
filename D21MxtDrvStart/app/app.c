/*
 * app.c
 *
 * Created: 2025/7/7 17:44:20
 *  Author: A41450
 */ 

#include <string.h>
#include <util/logging.h>
#include <hal/io.h>
#include <hal/bus.h>

#include "client/client_intf.h"

void app_init(void)
{
    u8 baud = 0;
    u8 addr = 0x4A;
    void * bus;

    DBG_INFO(DEBUG_INIT, "<App> Initialize\r");
    ioInit();

    bus = bus_initialize(BUS_I2C, baud, addr);

    client_intf_init(bus, NULL);
}

void app_run(void)
{
    client_intf_process();
}