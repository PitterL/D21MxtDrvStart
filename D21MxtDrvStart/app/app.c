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

void * g_bus_inf;
void app_init(void)
{
    u8 baud = 0;
    u8 addr = 0x4A;
  
    DBG_INFO(DEBUG_INIT, "<App> Initialize\r");
    ioInit();

    g_bus_inf = bus_initialize(BUS_I2C, baud, addr);
}

void app_deinit(void)
{
    DBG_INFO(DEBUG_INIT, "<App> Deinitialize\r");

    bus_deinit();
}

void app_start(void)
{
    DBG_INFO(DEBUG_INIT, "<App> Start\r");
    client_intf_init(g_bus_inf, NULL);
}

void app_stop(void)
{
    DBG_INFO(DEBUG_INIT, "<App> Stop\r");
    client_intf_deinit();
}

void app_reset(void)
{
    DBG_INFO(DEBUG_INIT, "<App> Reset\r");
    ioInit();
}

void app_run(void)
{
    client_intf_process();
}