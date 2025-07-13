/*
 * mcu_interface.h
 *
 * Created: 06/09/2019 10:50:05
 *  Author: A18425
 */ 

#ifndef __MCU_INTERFACE_H
#define __MCU_INTERFACE_H

#include <util/types.h>

/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to add or modify the system head file according to your MCU and compiler
 *************************************************************************************/
typedef void (*fn_compelete_poll_t)(void *);
typedef void *complete_param_t;

typedef struct {
    bool completion;
    fn_compelete_poll_t poll;
    complete_param_t param;
} completion_t;

#define COMP(_x)   ((_x).completion)
#define INIT_COMPLETION(_x) (COMP(_x) = false)
#define COMPLETE(_x) (COMP(_x) = true)
#define IS_COMPLETED(_x) (true == COMP(_x))
#define NOT_COMPLETED(_x) (false == COMP(_x))

#define COMP_SET_POLL(_x, _fn, _pa) {(_x).poll = (_fn); (_x).param = (_pa);}
#define COMP_EXECUTE_POLL(_x) ((_x).poll ? (_x).poll((_x).param): NULL)

// timer used to wait for completion and delay
void msleep(uint32_t timeout);
int8_t mxt_wait_for_completion(completion_t *comp, uint16_t timeout_ms);
int8_t mxt_wait_for_chg_active(uint16_t timeout_ms);

// irq handler 
#ifdef CONFIG_MXT_IRQ
#define IRQF_TRIGGER_NONE	    0x00
#define IRQF_TRIGGER_RISING	    0x01
#define IRQF_TRIGGER_FALLING	0x02
#define IRQF_TRIGGER_LOW	    0x08
u8 irq_get_trigger_type(u8 irq);

typedef void (*ext_irq_cb_t)(void);
void register_mxt_irq(uint8_t *irq, ext_irq_cb_t cb);

void enable_irq(uint8_t irq);
void disable_irq(uint8_t irq);
#endif

#ifdef CONFIG_MXT_CFG_UPGRADE
const u8 *get_file_device_info(void);
uint32_t get_file_block_info_crc(void);
const u8 *get_file_cfg_data(void);
u16 get_file_cfg_length(void);
uint32_t get_file_cfg_crc(void);
#endif

#ifdef CONFIG_MXT_BOOT
uint8_t client_app_addr(void /*client_controller_t*/ *client);
int8_t mxt_bootloader_read(void /*client_controller_t*/ *client, uint8_t i2c_addr, uint8_t *val, uint16_t count);
int8_t mxt_bootloader_write(void /*client_controller_t*/ *client, uint8_t i2c_addr, const uint8_t * const val, uint16_t count);
#endif

ssint_t __mxt_write_reg(void /*host_controller_t*/ *client, uint16_t reg, uint16_t len,
	const void *val);

ssint_t __mxt_read_reg(void /*host_controller_t*/ *client, uint16_t reg, uint16_t len,
    void *val);

typedef ssint_t (*cb_client_func_data_send)(uint8_t *data, uint8_t len);

int8_t client_intf_init(void /*bus_interface_t*/* intf, cb_client_func_data_send cb_send);
void client_intf_deinit(void);
void client_intf_process(void);
void client_intf_listener(/* i2c_msg_t*/void *msg);
int8_t client_intf_send(cb_client_func_data_send cb_send, uint16_t frame);
bool client_chg_active(void);
void client_reset_set(bool assert);

#endif /*__MCU_INTERFACE_H*/