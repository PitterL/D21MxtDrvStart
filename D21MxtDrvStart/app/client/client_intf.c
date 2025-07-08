
/*
 * mcu_interface.c
 *
 * Created: 06/09/2019 10:50:21
 *  Author: A18425
 */ 
/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to add or modify the system head file according to your MCU and compiler
 *************************************************************************************/
#include <string.h>
#include <util/logging.h>
#include <hal/bus.h>
#include <hal/i2c.h>
#include <hal/io.h>
#include <hal_delay.h>
#include "include/asm-generic/errno.h"         /* use the error type */
#include "atmel_mxt_ts.h"


/*************************************************************************************
 ***********************************Modify Note***************************************
The lock and unlock should be modified based on your MCU atomic definition.
 *************************************************************************************/
// #define delay_ms(_x) _delay_ms(_x)
#ifdef LOCK
#undef LOCK
#endif
#define  LOCK() cpu_irq_disable()
#define  UNLOCK() cpu_irq_enable() 

typedef union {
	struct {
		uint16_t x;
		uint16_t y;
	};

	uint32_t value;
} __attribute__((__packed__)) point_t;

#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER
// Define the touch input report data structure
typedef struct {
	struct {
		uint8_t tipSwitchAndRange:2;
		uint8_t rsv0:6;
	};

	uint8_t contactId;

	point_t point;
} touch_collection_t;

typedef struct {
	uint8_t reportID;
#define USB_HID_DIGITIZER_REPORT_TOUCH_USAGE_REPORT_COUNT 2U
	touch_collection_t collection[USB_HID_DIGITIZER_REPORT_TOUCH_USAGE_REPORT_COUNT];
	uint16_t scanTime;
	uint8_t num_touches;
} __attribute__((__packed__)) TouchScreenReport_t;

// Define the keyboard input report data structure
typedef struct {
	uint8_t reportID;						// reporter ID
	uint8_t modifier;
	uint8_t rsv;
    uint8_t keys[USB_HID_DIGITIZER_REPORT_KEY_USAGE_COUNT];        // Keyboard input (supports up to x keys)
} __attribute__((__packed__)) KeyboardReport_t;

#define NUM_TOUCH_SLOTS USB_HID_DIGITIZER_REPORT_TOUCH_USAGE_MAX_COUNT
#else
#define NUM_TOUCH_SLOTS 10
#endif

typedef struct {
	struct {
		uint8_t uid: 7;
		uint8_t pressed: 1;
	};
	point_t point;
} mt_slot_t;

#define SLOT_USED(_s) ((_s).uid != 0)
#define SLOT_UNUSED(_s) ((_s).uid == 0)
#define SLOT_PRESSED(_s) ((_s).pressed)
#define SLOT_RELEASE(_s) (!(_s).pressed)

typedef struct {
	bool liftup;
	uint8_t curr_slot;
	uint8_t max_slots;
	mt_slot_t slots[NUM_TOUCH_SLOTS];
} touch_slots_t;

typedef struct {
	integer_size_t keystatus;
} button_state_t;

enum { STATUS_INVALID, STATUS_INIT, NUM_CC_STATUS };

typedef struct {
	uint8_t state: 4;
	uint8_t rsv: 2;
	uint8_t tch_rdy: 1;
	uint8_t btn_rdy: 1;
} cc_status_t;

typedef struct client_controller {
	uint8_t addr; /* app address */
	bus_interface_t *bus;
	cc_status_t status;
	touch_slots_t touch_slots;
	button_state_t button_state;
	cb_client_func_data_send cb_send;
} client_controller_t;

client_controller_t g_client_controller;

#define CC_INIT(_c) ((_c)->status.state >= STATUS_INIT)
// #define CC_READY(_c) ((_c)->status == STATUS_READY)
#define CC_SET_STATUS(_c, _s) ((_c)->status.state = (_s))
#define CC_SET_TOUCH_READY(_c, _r) ((_c)->status.tch_rdy = (_r))
#define CC_TCH_READY(_c) ((_c)->status.tch_rdy)
#define CC_SET_BUTTON_READY(_c, _r) ((_c)->status.btn_rdy = (_r))
#define CC_BTN_READY(_c) ((_c)->status.btn_rdy)


#ifdef CONFIG_MXT_CFG_UPGRADE
/*************************************************************************************
 ***********************************Modify Note***************************************
 If there's no config to upgrade, the array should be null; Otherwise, you need to 
 copy the config array using the raw2array tool. Please contact the config provider
 to get the tool.
 *************************************************************************************/
#if 1
uint8_t file_device_info[] = {0,0,0,0,0,0,0};
uint32_t file_block_info_crc = 0;
uint32_t file_cfg_crc = 0;
uint8_t file_cfg_data[] = {};
#endif

#if 0
uint8_t file_device_info[] = {0xA4, 0x19, 0x10, 0xAA, 0x20, 0x14, 0x28};
uint32_t file_block_info_crc = 0xE356C3;
uint32_t file_cfg_crc = 0x82A64E;
uint8_t file_cfg_data[] = {
	0x0044, 0x0000, 0x0049, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0026, 0x0000, 0x0040, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0047, 0x0000, 0x00C8, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x0F, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x006E, 0x0000, 0x0028, 0x11, 0x00, 0x59, 0x07, 0x51, 0x09, 0x19, 0x09, 0x89, 0x0A, 0x71, 0x0B, 0x49, 0x0B, 0xD1, 0x0C, 0x69, 0x0D, 0xE1, 0x0C, 0x89, 0x0E, 0x69, 0x0E, 0x99, 0x0E, 0x51, 0x0F, 0xC9, 0x0F, 0x69, 0x0D, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0001, 0x0028, 0x01, 0x00, 0xE1, 0x09, 0x41, 0x0B, 0xE9, 0x0A, 0x41, 0x0A, 0x81, 0x09, 0xC9, 0x08, 0x61, 0x08, 0xD9, 0x07, 0x61, 0x04, 0x89, 0x0B, 0x09, 0x0B, 0x49, 0x0B, 0xE9, 0x09, 0x39, 0x09, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0002, 0x0028, 0x01, 0x00, 0x41, 0x0A, 0xA1, 0x09, 0xA1, 0x09, 0x29, 0x09, 0x91, 0x07, 0xA1, 0x07, 0x51, 0x07, 0xD9, 0x05, 0x29, 0x05, 0xA1, 0x0A, 0x99, 0x09, 0x29, 0x0A, 0x29, 0x08, 0x99, 0x06, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0003, 0x0028, 0x11, 0x00, 0x51, 0x07, 0x19, 0x09, 0xE9, 0x08, 0x49, 0x0A, 0x39, 0x0B, 0x49, 0x0B, 0xA9, 0x0C, 0x89, 0x0D, 0x01, 0x0D, 0x81, 0x0E, 0x91, 0x0E, 0x91, 0x0E, 0x69, 0x0F, 0xB9, 0x0F, 0x69, 0x0D, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0004, 0x0028, 0x01, 0x00, 0xE1, 0x09, 0x51, 0x0B, 0xF1, 0x0A, 0x61, 0x0A, 0x91, 0x09, 0xD1, 0x08, 0x61, 0x08, 0xD9, 0x07, 0x41, 0x04, 0x91, 0x0B, 0xC9, 0x0A, 0x49, 0x0B, 0xD1, 0x09, 0x29, 0x09, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0005, 0x0028, 0x01, 0x00, 0x11, 0x0A, 0xA1, 0x09, 0x89, 0x09, 0x39, 0x09, 0x89, 0x07, 0xA1, 0x07, 0x51, 0x07, 0xD1, 0x05, 0x19, 0x05, 0xA1, 0x0A, 0x99, 0x09, 0x31, 0x0A, 0x39, 0x08, 0xA9, 0x06, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00,
	0x006E, 0x0006, 0x0028, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0xCB, 0x0F, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00,
	0x006E, 0x0007, 0x0028, 0x03, 0x00, 0x13, 0x01, 0x03, 0x01, 0x03, 0x01, 0x13, 0x01, 0x13, 0x01, 0x1B, 0x01, 0x23, 0x01, 0x2B, 0x01, 0x53, 0x01, 0xF3, 0x00, 0x03, 0x01, 0x03, 0x01, 0x13, 0x01, 0x1B, 0x01, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00,
	0x006E, 0x0008, 0x0028, 0x03, 0x00, 0x03, 0x01, 0x0B, 0x01, 0x0B, 0x01, 0x13, 0x01, 0x1B, 0x01, 0x23, 0x01, 0x23, 0x01, 0x33, 0x01, 0x3B, 0x01, 0xF3, 0x00, 0x03, 0x01, 0x03, 0x01, 0x1B, 0x01, 0x2B, 0x01, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00, 0x03, 0x00,
	0x0076, 0x0000, 0x0003, 0x00, 0x00, 0x00,
	0x0007, 0x0000, 0x0005, 0xFF, 0xFF, 0x32, 0x42, 0x00,
	0x0008, 0x0000, 0x000F, 0x32, 0x00, 0x05, 0x05, 0xC8, 0x00, 0x00, 0x00, 0x0F, 0xD8, 0x0B, 0x01, 0x01, 0x01, 0x80,
	0x000F, 0x0000, 0x000B, 0x03, 0x1A, 0x0E, 0x02, 0x02, 0x00, 0x0E, 0x46, 0x02, 0x0F, 0x00,
	0x000F, 0x0001, 0x000B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0012, 0x0000, 0x0002, 0x00, 0x00,
	0x0013, 0x0000, 0x0010, 0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0018, 0x0000, 0x0013, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0019, 0x0000, 0x0016, 0x02, 0x00, 0xCC, 0x5B, 0x2C, 0x4C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC8, 0xD0, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x001B, 0x0000, 0x0007, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0028, 0x0000, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x002A, 0x0000, 0x000D, 0x00, 0x00, 0x32, 0x23, 0xC3, 0x05, 0x00, 0x00, 0x01, 0x00, 0x19, 0x04, 0x00,
	0x002E, 0x0000, 0x000C, 0x02, 0x00, 0x10, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00,
	0x002F, 0x0000, 0x002E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0038, 0x0000, 0x0024, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x003D, 0x0000, 0x0005, 0x01, 0x00, 0x00, 0x50, 0xC3,
	0x003D, 0x0001, 0x0005, 0x01, 0x00, 0x00, 0x30, 0x75,
	0x003D, 0x0002, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x003D, 0x0003, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x003D, 0x0004, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x003D, 0x0005, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0041, 0x0000, 0x0017, 0x81, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0041, 0x0001, 0x0017, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0041, 0x0002, 0x0017, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x0000, 0x000A, 0x00, 0x02, 0x00, 0x3D, 0x00, 0x00, 0x01, 0x01, 0x00, 0x00,
	0x0046, 0x0001, 0x000A, 0x00, 0x02, 0x00, 0x3D, 0x00, 0x01, 0x01, 0x05, 0x00, 0x00,
	0x0046, 0x0002, 0x000A, 0x00, 0x0B, 0x00, 0x3D, 0x00, 0x01, 0x01, 0x09, 0x00, 0x00,
	0x0046, 0x0003, 0x000A, 0x00, 0x0A, 0x00, 0x3D, 0x00, 0x01, 0x01, 0x0D, 0x00, 0x00,
	0x0046, 0x0004, 0x000A, 0x01, 0x0D, 0x00, 0x08, 0x00, 0x00, 0x06, 0x0E, 0x00, 0x03,
	0x0046, 0x0005, 0x000A, 0x01, 0x0D, 0x00, 0x46, 0x00, 0x00, 0x00, 0x12, 0x00, 0x00,
	0x0046, 0x0006, 0x000A, 0x01, 0x0E, 0x00, 0x46, 0x00, 0x01, 0x00, 0x13, 0x00, 0x00,
	0x0046, 0x0007, 0x000A, 0x01, 0x0E, 0x00, 0x46, 0x00, 0x02, 0x00, 0x14, 0x00, 0x00,
	0x0046, 0x0008, 0x000A, 0x01, 0x0E, 0x00, 0x46, 0x00, 0x03, 0x00, 0x15, 0x00, 0x00,
	0x0046, 0x0009, 0x000A, 0x01, 0x0E, 0x00, 0x08, 0x00, 0x00, 0x0A, 0x16, 0x00, 0x02,
	0x0046, 0x000A, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x000B, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x000C, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x000D, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x000E, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x000F, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x0010, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x0011, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x0012, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0046, 0x0013, 0x000A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0048, 0x0000, 0x0055, 0xFD, 0x00, 0x00, 0x01, 0x00, 0xFF, 0x01, 0x00, 0x00, 0x0B, 0x00, 0x00, 0x00, 0x0A, 0x20, 0x5A, 0x08, 0x0E, 0x00, 0x5D, 0x01, 0x37, 0x19, 0x05, 0x50, 0x6E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x10, 0x10, 0x10, 0x10, 0x10, 0x00, 0x00, 0x1E, 0x00, 0x01, 0x37, 0x19, 0x05, 0x50, 0x6E, 0x20, 0x20, 0x20, 0x20, 0x20, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x0A, 0x2D, 0x58, 0x01, 0x37, 0x19, 0x05, 0x50, 0x6E, 0x30, 0x30, 0x30, 0x30, 0x30, 0x20, 0x20, 0x20, 0x20, 0x20, 0x00, 0x08, 0x00, 0x58, 0x00, 0x00, 0x00, 0x03, 0x02,
	0x004D, 0x0000, 0x0002, 0x00, 0x00,
	0x004E, 0x0000, 0x000C, 0x80, 0x05, 0x03, 0x01, 0x0A, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x004F, 0x0000, 0x0004, 0x00, 0x00, 0x00, 0x00,
	0x004F, 0x0001, 0x0004, 0x00, 0x00, 0x00, 0x00,
	0x004F, 0x0002, 0x0004, 0x00, 0x00, 0x00, 0x00,
	0x0050, 0x0000, 0x000C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0054, 0x0000, 0x0004, 0x00, 0x00, 0x00, 0x00,
	0x0064, 0x0000, 0x003C, 0x8F, 0x80, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x19, 0x2A, 0x00, 0x00, 0xFF, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0D, 0x2A, 0x00, 0x00, 0xCF, 0x02, 0x00, 0x00, 0x0E, 0x0B, 0x46, 0x0F, 0x28, 0x00, 0x00, 0x0A, 0x3C, 0x0A, 0x00, 0x02, 0x02, 0x02, 0x00, 0x0A, 0x42, 0xDC, 0x28, 0x03, 0x00, 0x02, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0065, 0x0000, 0x001E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0068, 0x0000, 0x000B, 0x01, 0x18, 0x50, 0x0F, 0x32, 0x08, 0x14, 0x50, 0x0F, 0x32, 0x08,
	0x006C, 0x0000, 0x004B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x006D, 0x0000, 0x0009, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
	0x006F, 0x0000, 0x001B, 0x80, 0x08, 0x3C, 0x2D, 0x18, 0x18, 0x05, 0x05, 0x00, 0x78, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x33, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x006F, 0x0001, 0x001B, 0x0C, 0x08, 0x2D, 0x37, 0x40, 0x40, 0x0F, 0x05, 0x00, 0xFF, 0x23, 0x02, 0x00, 0x00, 0x00, 0x00, 0x3C, 0x46, 0x1E, 0x00, 0x35, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x006F, 0x0002, 0x001B, 0x00, 0x08, 0x3C, 0x2D, 0x18, 0x18, 0x0F, 0x05, 0x00, 0xFF, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0070, 0x0000, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0070, 0x0001, 0x0005, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x0071, 0x0000, 0x0003, 0x01, 0x08, 0x00,
};
#endif

const uint8_t *get_file_device_info(void)
{
	return file_device_info;
}

uint32_t get_file_block_info_crc(void)
{
	return file_block_info_crc;
}

const uint8_t *get_file_cfg_data(void)
{
	return file_cfg_data;
}

/* get the length of config data here for use */
uint16_t get_file_cfg_length(void)
{
	return sizeof(file_cfg_data);
}

uint32_t get_file_cfg_crc(void)
{
	return file_cfg_crc;
}

#endif 

/*************************************************************************************
 ***********************************Modify Note***************************************
 You may need to use the delay function that your MCU implemented
 *************************************************************************************/
void msleep(uint32_t timeout)
{
	delay_ms(timeout);
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to use a timer to implement this function as your MCU can do. 
 Wait for the value of completion to vary with time limit.
 *************************************************************************************/
int8_t mxt_wait_for_completion(completion_t *completion, uint16_t timeout_ms)
{
	uint16_t  timer_1ms_count = 0;
	
	while (++timer_1ms_count < timeout_ms) {
		if (IS_COMPLETED(*completion)) {
			INIT_COMPLETION(*completion);
			return 0;
		}

		msleep(1);   /* delay for 1ms */
	}
	
	dev_err("Wait for completion timed out.\n");
	
	return -ETIMEDOUT;
}

int8_t mxt_wait_for_chg_active(uint16_t timeout_ms)
{
	uint16_t  timer_1ms_count = 0;
	
	while (++timer_1ms_count < timeout_ms) {
		if (client_chg_active()) {
			return 0;
		}

		msleep(1);   /* delay for 1ms */
	}
	
	dev_err("Wait for chg active timed out.\n");
	
	return -ETIMEDOUT;
}

#ifdef CONFIG_MXT_BOOT
uint8_t client_app_addr(void /*client_controller_t*/ *client)
{
	struct client_controller *cc = (client_controller_t *)client;

	return cc->addr;
}
/*************************************************************************************
 ***********************************Modify Note***************************************
 Implemented with your MCU I2C transfer function.
 Read the number of count values from the 7 bit bootloader I2C address.
 *************************************************************************************/
int8_t mxt_bootloader_read(void /*client_controller_t*/ *client, uint8_t i2c_addr, uint8_t *val, uint8_t count)
{
	struct client_controller *cc = (client_controller_t *)client;
	struct bus_interface *bus = cc->bus;	
	int8_t ret;
	i2c_msg_t message;

	message.addr = i2c_addr;
	message.flag = I2C_M_STOP | I2C_M_RD;
	message.len = count;
	message.buf = val;

	if (!bus || !bus->cb_xfer)
		return -EIO;

	ret = bus->cb_xfer(bus->dbc, &message, 1);
	if (ret) {
		dev_err("<Client> i2c boot read failed (%d)\r", ret);
	}

	return ret;
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 Implemented with your MCU I2C transfer function.
 Write the number of count values to the 10 bit bootloader I2C address
 *************************************************************************************/
int8_t mxt_bootloader_write(void /*client_controller_t*/ *client, uint8_t i2c_addr, const uint8_t * const val, uint8_t count)
{
	struct client_controller *cc = (client_controller_t *)client;
	struct bus_interface *bus = cc->bus;	
	int8_t ret;
	i2c_msg_t message;

	message.addr = i2c_addr;
	message.flag = I2C_M_STOP;
	message.len = count;
	message.buf = (uint8_t *)val;

	if (!bus || !bus->cb_xfer)
		return -EIO;

	ret = bus->cb_xfer(bus->dbc, &message, 1);
	if (ret) {
		dev_err("<Client> i2c boot write failed (%d)\r", ret);
	}

	return ret;
}
#endif

#ifdef CONFIG_MXT_HA_SEQNUM
// update the sequence number based on the flag 
static uint8_t mxt_update_seq_num(struct mxt_data *data, bool reset_counter, uint8_t counter_value)
{
	uint8_t current_val;

	current_val = data->msg_num.txseq_num;

	if (reset_counter) {
		data->msg_num.txseq_num = counter_value;
		} else {
		data->msg_num.txseq_num++;
	}

	return current_val;
}

// update the sequence number with lock
uint8_t mxt_update_seq_num_lock(struct mxt_data *data, bool reset_counter, uint8_t counter_value)
{
	uint8_t val;

	LOCK();

	val = mxt_update_seq_num(data, reset_counter, counter_value);

	UNLOCK();
	
	return val;
}

// 8 bit crc calculation for message check
static uint8_t mxt_calc_crc8(unsigned char crc, unsigned char data)
{

	static const uint8_t crcpoly = 0x8C;
	uint8_t index;
	uint8_t fb;
	index = 8;
	
	do {
		fb = (crc ^ data) & 0x01;
		data >>= 1;
		crc >>= 1;
		if (fb)
		crc ^= crcpoly;
	} while (--index);
	
	return crc;
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 Implemented with your MCU I2C transfer function.
 Read the number of len values with crc from the 7 bit normal address, 16 bit reg.
 Write addr: 2 byte address, 1 byte sequence number, 1 byte 8 bit crc
 Read Data: if it is T5 or T144's address, need to check the crc of all the data 
 *************************************************************************************/
int8_t mxt_read_reg_crc(uint16_t reg, uint16_t len, void *val, struct mxt_data *data)
{
	struct _i2c_m_msg msg;
	uint8_t buf[4];
	int8_t ret;
	bool retry = false;
	struct io_descriptor *I2C_Mxt_io;
	uint8_t i, count;
	uint8_t crc_data = 0;
	char *ptr_data;
	
    LOCK();

	//Set address pointer
	count = 4;	//16bit addr, tx_seq_num, 8bit crc

retry_read:
	buf[0] = reg & 0xff;
	buf[1] = (reg >> 8) & 0xff;
	buf[2] = mxt_update_seq_num(data, false, 0);

	for (i = 0; i < (count - 1); i++) {
		crc_data = mxt_calc_crc8(crc_data, buf[i]);
	}

	buf[3] = crc_data;

	/* Write register */
	msg.addr   = data->i2c_addr;
	msg.len    = count;
	msg.flags  = 0;
	msg.buffer = buf;

	ret = _i2c_m_sync_transfer(&I2C_Mxt.device, &msg);

	if (ret != 0) {
		/* error occurred */
        /* If the write reg address failed, that means slave may not get the packet, reverse the seq num 
			Note this is not granteed operation, that meanings seq num might mis-matched
		*/ 
		mxt_update_seq_num(data, true, buf[2]);
		goto i2c_end;
	}

	/* Read data */
	msg.flags  = I2C_M_STOP | I2C_M_RD;
	msg.buffer = val;
	msg.len    = len;

	ret = _i2c_m_sync_transfer(&I2C_Mxt.device, &msg);

	if (ret == 0) {
		ptr_data = val;

        // only T5 and T144 need to check 8 bit CRC, 
		// if reg equals 0, T5 and T144 have not get the parsed address yet
		if (reg != 0 && (reg == data->T5_address || reg == data->count_address.T144)) {
			crc_data = 0;
			for (i = 0; i < (len - 1); i++) {
				crc_data = mxt_calc_crc8(crc_data, ptr_data[i]);
				//dev_dbg("Data = [%x], crc8 =  %x\n", ((char *) ptr_data)[i], crc_data);
			}

			if (crc_data == ptr_data[len - 1]){
				//dev_dbg("T5 Read CRC Passed\n");
			}
			else {
				//dev_dbg("T5 Read CRC Failed\n");
				ret = -EIO;       // return error for resync
				goto i2c_end;
			}
		}
		ret = 0;

	} else {
		/* error occurred */
		if (!retry) {
			dev_dbg("\nmxt_read_reg: i2c retry\n");
			msleep(MXT_WAKEUP_TIME);
			retry = true;
			goto retry_read;
		} else {
			    dev_err("mxt_read_reg: i2c transfer failed (%d)\n", ret);
			ret = -EIO;
			goto i2c_end;
		}
	}

i2c_end:
	UNLOCK();
	
	return ret;
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 Implemented with your MCU I2C transfer function.
 Write the number of len values to the 7 bit normal address, 16 bit reg, need to 
 write only one time, need to comply to the I2C write sequence in the datasheet, 
 Otherwise it can not write successfully. Please note that the maximum buffer size
 should be MXT_MAX_BLOCK_WRITE add 4.
 Write process: 2 byte address, max 11 bytes data, 1 byte sequence number, 1 byte 8 bit crc
 *************************************************************************************/
int8_t mxt_write_reg_crc(uint16_t reg, uint16_t length, void *val, struct mxt_data *data)
{
	uint8_t msgbuf[15];
	struct _i2c_m_msg msg;
	uint8_t databuf[MXT_MAX_BLOCK_WRITE + 4];
	//bool retry = false;
	int32_t           ret;
	struct io_descriptor *I2C_Mxt_io;
	//size_t len;
	size_t msg_count;
	uint8_t crc_data = 0;
	int8_t i, j;
	uint16_t retry_counter = 0;
	uint16_t bytesToWrite = 0;
	uint16_t write_addr = 0;
	uint16_t bytesWritten = 0;
	uint8_t max_data_length = 11;
	volatile uint16_t message_length = 0;
	
	LOCK();
	
	i2c_m_sync_get_io_descriptor(&I2C_Mxt, &I2C_Mxt_io);
	i2c_m_sync_enable(&I2C_Mxt);
	i2c_m_sync_set_slaveaddr(&I2C_Mxt, data->i2c_addr, I2C_M_SEVEN);
	
	//len = length + 2;
	bytesToWrite = length;

	//Limit size of data packet
	if (length > max_data_length){
		message_length = 11;
	} else {
		message_length = length;
	}

	msg_count = message_length + 4;
	
	if (!(length == 0x00))	//Need this or else memory crash
	    memcpy(&databuf[0], val, length);	//Copy only first message to databuf

	do {
		write_addr = reg + bytesWritten;
		//dev_dbg("Reg address %x\n", write_addr);

		msgbuf[0] = write_addr & 0xff;
		msgbuf[1] = (write_addr >> 8) & 0xff;
		msgbuf[msg_count - 2] = mxt_update_seq_num(data, false, 0);

		j = 0;

		while (j < message_length){
			//Copy current messasge into msgbuffer
			msgbuf[2 + j] = databuf[bytesWritten + j];
			j++;
		}

		crc_data = 0;

		for (i = 0; i < (msg_count - 1); i++) {
			crc_data = mxt_calc_crc8(crc_data, msgbuf[i]);

			//dev_dbg("Write CRC: Data[%d] = %x, crc = 0x%x\n", i, msgbuf[i], crc_data);
		}
		
		msgbuf[msg_count - 1] = crc_data;

	//retry_write:
	    msg.addr   = data->i2c_addr;
	    msg.buffer = msgbuf;
	    msg.flags  = I2C_M_STOP;
	    msg.len    = msg_count;

	    ret = _i2c_m_sync_transfer(&I2C_Mxt.device, &msg);
		
		if (ret == 0) {
			bytesWritten = bytesWritten + message_length;	//Track only bytes in buf
			bytesToWrite = bytesToWrite - message_length;

			//dev_info("bytesWritten %i, bytesToWrite %i\n", bytesWritten, bytesToWrite);
			retry_counter = 0;

			if (bytesToWrite < message_length) {
				message_length = bytesToWrite;
				msg_count = message_length + 4;
			}
		} else {
			ret = -EIO;
			dev_err("<Client> i2c send failed (%d)\r", ret);
			/* If the i2c-write failed, that means slave may not get the packet, reverse the seq num 
				Note this is not granteed operation, that meanings seq num might mis-matched
			*/
			mxt_update_seq_num(data, true, msgbuf[msg_count - 2]);
		}

		retry_counter++;

		if (retry_counter == 10)
		    break;

	} while (bytesToWrite > 0);		
	
	UNLOCK();
	
	return ret;
}
#endif

ssint_t __mxt_read_reg(void /*client_controller_t*/ *client,
	uint16_t reg, uint16_t len, void *val)
{
	struct client_controller *cc = (client_controller_t *)client;
	struct bus_interface *bus = cc->bus;
	// uint8_t addr  = cc->addr;
	ssint_t ret;

	i2c_msg_t msg[2] = {
		{ /*.addr = addr,*/ .buf = &reg, .len = sizeof(reg), .flag = 0 }, 
		{ /*.addr = addr,*/ .buf = val, .len = len, .flag = I2C_M_RD | I2C_M_STOP } 
	};

	if (!bus || !bus->cb_xfer)
		return -EIO;
	
	ret = bus->cb_xfer(bus->dbc, msg, ARRAY_SIZE(msg));
	if (ret) {
		dev_err("<Client> i2c read reg transfer failed (%d)\r", ret);
	}

	return ret;
}

ssint_t __mxt_write_reg(void /*client_controller_t*/ *client, uint16_t reg, uint16_t len,
	const void *val)
{
	struct client_controller *cc = (client_controller_t *)client;
	struct bus_interface *bus = cc->bus;
	ssint_t ret;

	i2c_msg_t msg[2] = { 
		{ /*.addr = addr,*/ .buf = &reg, .len = sizeof(reg), .flag = 0}, 
		{ /*.addr = addr,*/ .buf = (void *)val, .len = len, .flag = I2C_M_STOP} 
	};

	if (!bus || !bus->cb_xfer)
		return -EIO;
	
	ret = bus->cb_xfer(bus->dbc, msg, ARRAY_SIZE(msg));
	if (ret) {
		dev_err("<Client> i2c write reg transfer failed (%d)\r", ret);
	}

	return ret;
}

#ifdef CONFIG_MXT_IRQ
/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to call the get interrupt trigger type function in your MCU.
 *************************************************************************************/
/* Check the trigger mode of the interrupt */
uint8_t irq_get_trigger_type(uint8_t irq)
{
	return IRQF_TRIGGER_LOW;
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to call the interrupt callback register function in your MCU.
 *************************************************************************************/
/* Register the maxtouch interrupt callback function to the MCU */
void register_mxt_irq(uint8_t *irq, ext_irq_cb_t mxt_interrupt)
{
	// register mxt_interrupt()
	*irq = 1;
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to call the interrupt enable function in your MCU  
 *************************************************************************************/
/* Enable the interrupt */
void enable_irq(uint8_t irq)
{
	// Enabled irq
}

/*************************************************************************************
 ***********************************Modify Note***************************************
 You need to call the interrupt disable function in your MCU
 *************************************************************************************/
/* Disable the interrupt */
void disable_irq(uint8_t irq)
{
	// Disable irq
}
#endif

void input_set_slot_state(touch_slots_t *ts, uint8_t id, uint16_t x, uint16_t y, bool pressed)
{
	mt_slot_t *st = ts->slots;
	uint8_t uid, i, pos = NUM_TOUCH_SLOTS;

	uid = id + 1;
	for ( i = 0; i < NUM_TOUCH_SLOTS; i++ ) {
		if (st[i].uid == uid) {
			// Slot id is existed
			pos = i;
			break;
		} else if (SLOT_UNUSED(st[i])) {
			// Record first unused slot if pressed
			if (pressed) {
				if (pos == NUM_TOUCH_SLOTS) {
					pos = i;
				}
			}
		}
	}

	// Fill slot data
	if (pos < NUM_TOUCH_SLOTS) {
		st[pos].uid = uid;
		st[pos].pressed = pressed;
		st[pos].point.x = x;
		st[pos].point.y = y;
	} else {
		if (pressed) {
			DBG(DEBUG_WARN, "<Client> Slots Full for id %d, x %d, y %d, pressed %d", (void *)st, sizeof(ts->slots), "%02X: ",
				id, x, y, pressed);
		}
	}
}

uint8_t input_slots_used_count(touch_slots_t *ts)
{
	mt_slot_t *st = ts->slots;
	uint8_t i, count = 0;

	for ( i = 0; i < NUM_TOUCH_SLOTS; i++ ) {
		if (SLOT_USED(st[i])) {
			count++;
		}
	}

	return count;
}

uint8_t input_slots_used_max(touch_slots_t *ts)
{
	mt_slot_t *st = ts->slots;
	uint8_t i, pos;

	st = ts->slots;
	for ( i = 0; i < NUM_TOUCH_SLOTS; i++ ) {
		pos = NUM_TOUCH_SLOTS - i;
		if (SLOT_USED(st[pos - 1])) {
			return pos;
		}
	}

	return 0;
}

void input_slots_free(mt_slot_t *st)
{
	memset(st, 0, sizeof(*st));
}

void client_touch_call_event(uint8_t id, uint8_t status, uint16_t x, uint16_t y, uint8_t type, uint8_t area, uint8_t amplitude)
{
	client_controller_t *cc = &g_client_controller;
	touch_slots_t *ts = &cc->touch_slots;

	if (!CC_INIT(cc))
		return;

	if (id >= NUM_TOUCH_SLOTS) {
		return;
	}

	DBG_INFO(DEBUG_CLIENT, "<Client> Event: id %d, status %02X, x %d, y %d", id, status, x, y);

	input_set_slot_state(ts, id, x, y, (status & MXT_T100_DETECT)? true: false);
	
	CC_SET_TOUCH_READY(cc, true);
}

#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER
/*
    Send touch data to USB host through IN Token, this function called by each USB SOF Frame
    @cb_send: callback for send function, the data is handled by API if return true
	@frame: usb frame no
    @return: ZERO: success; -ENODATA: nothing to send; -EAGAIN: continue to send; Other value: falied code
*/
int8_t client_touch_send(cb_client_func_data_send cb_send, uint16_t frame)
{
	client_controller_t *cc = &g_client_controller;
	touch_slots_t *ts = &cc->touch_slots;
	TouchScreenReport_t touch_report = { .reportID = UDI_HID_REPORT_ID_MTOUCH };
	uint8_t i, curr, max_slots, num_touches;
	mt_slot_t *st;
	int8_t result;

	if (!CC_TCH_READY(cc)) {
		return -ENODATA;
	}

	curr = ts->curr_slot;
	max_slots = input_slots_used_max(ts);
	// first slot
	if (curr == 0) {
		if (max_slots > ts->max_slots) {
			ts->max_slots = max_slots;
		}
	}

	num_touches = input_slots_used_count(ts);
	DBG(DEBUG_CLIENT, "<Client> Slots %d, touches %d, curr %d, liftup %d cc %d\r\n", (void *)ts->slots, sizeof(ts->slots), "%02X ",
		ts->max_slots, num_touches, curr, ts->liftup, cc->status);

	// Fill the report data
	st = &ts->slots[curr];
	for ( i = 0; i < ARRAY_SIZE(touch_report.collection); i++ ) {
		touch_report.collection[i].tipSwitchAndRange = SLOT_USED(st[0])? 3: 0;
		touch_report.collection[i].rsv0 = 0;
		touch_report.collection[i].contactId = curr + i + 1;
		touch_report.collection[i].point.value = st->point.value;

		// Free slot when release
		if (SLOT_RELEASE(st[0]) && SLOT_USED(st[0])) {
			input_slots_free(st);
		}
		
		st++;
	}

	touch_report.num_touches = curr == 0? ts->max_slots: 0;
	touch_report.scanTime = frame;

	DBG(DEBUG_CLIENT, "<Client> Slots %d, touches %d, curr %d, liftup %d status %d\r\n", (void *)&touch_report, sizeof(touch_report), "%02X ", 
		ts->max_slots, num_touches, curr, ts->liftup, cc->status);

	// Send Touch Screen data
	result = cb_send((uint8_t *)&touch_report, sizeof(touch_report));
	if (result) {
		dev_err("<Client> client send touch report failed %d\r", result);
		result = -EIO;
	} else {
		result = -EAGAIN;
		// clear report if no finger touched
		if (max_slots == 0) {
			if (curr == 0) {
				if (!ts->liftup) {
					ts->liftup = true;
					DBG_INFO(DEBUG_NONE, "<Client> Clear fingers, slots %d", ts->max_slots);
				}
			}
		} else {
			ts->liftup = false;
		}

		curr += ARRAY_SIZE(touch_report.collection);
		// report at the final slot
		if (curr >= ts->max_slots) {
			if (ts->liftup) {
				DBG_INFO(DEBUG_CLIENT, "<Client> Lift up");
				ts->liftup = false;
				ts->max_slots = 0;
				result = 0;
			}

			// round to front
			curr = 0;
		}

		ts->curr_slot = curr;
		DBG_INFO(DEBUG_NONE, "<Client> next curr %d", curr);
	}

	return result;
}

#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER_KEYBOARD
uint8_t ascii_to_hid(uint8_t ascii_char) {
    if (ascii_char >= 'a' && ascii_char <= 'z') {
        return 0x04 + (ascii_char - 'a');
    } else if (ascii_char >= 'A' && ascii_char <= 'Z') {
        return 0x04 + (ascii_char - 'A');
    } else if (ascii_char >= '1' && ascii_char <= '9') {
        return 0x1E + (ascii_char - '1');
    } else if (ascii_char == '0') {
        return 0x27;
    } else if (ascii_char == ' ') {
        return 0x2C;
    } else if (ascii_char == '\n') {
        return 0x28;
    }
    // 其他字符需要特殊处理
    return 0x00; // No Event
}

enum { LEFT_CTRL = 0, LEFT_SHIFT, LEFT_ALT, LEFT_GUI, RIGHT_CTRL, RIGHT_SHIFT, RIGHT_ALT, RIGHT_GUI };

void client_button_call_event(uint8_t id, bool pressed)
{
	client_controller_t *cc = &g_client_controller;
	button_state_t *btn = &cc->button_state;

	if (!CC_INIT(cc))
		return;

	if (pressed) {
		SET_BIT(btn->keystatus, id);
	} else {
		CLR_BIT(btn->keystatus, id);
	}

	CC_SET_BUTTON_READY(cc, true);
}

/*
    Send button data to USB host through IN Token, this function called by each USB SOF Frame
    @cb_send: callback for send function, the data is handled by API if return true
	@frame: usb frame no
    @return: ZERO: success; -ENODATA: nothing to send; Other value: falied code
*/
int8_t client_button_send(cb_client_func_data_send cb_send, uint16_t frame)
{
	client_controller_t *cc = &g_client_controller;
	button_state_t *btn = &cc->button_state;
	KeyboardReport_t button_report = {.reportID = UDI_HID_REPORT_ID_BUTTONS, .modifier = 0 };
	uint8_t key, count, ascode, usage;
	int8_t result = -ENODATA;

	if (!CC_BTN_READY(cc)) {
		return result;
	}

	for ( key = 0, count = 0; key < _INTEGRAL_BITS; key++ ) {
		if(!TEST_BIT(btn->keystatus, key))
			continue;

		ascode = obp_get_keycode(key);
		if (ascode == 0x00) {
			continue;
		}

		usage = ascii_to_hid(ascode);
		if (usage == 0x00) {
			continue;
		}

		dev_dbg("<Client> key id %d ascii %02X->Hid %02X\r", key, ascode, usage);

		// add button to buffer			
		button_report.keys[count] = usage;

		// modifier
		if (ascode >= 'A' && ascode <= 'Z') {
			button_report.modifier = BIT(LEFT_SHIFT); // Shift modifier
		}

		count++;
		if (count >= USB_HID_DIGITIZER_REPORT_KEY_USAGE_COUNT) {
			// Full
			break;
		}
	}

	result = cb_send((uint8_t *)&button_report, sizeof(button_report));
	if (!result) {
		dev_err("<Client> client send touchscreen failed, retry later\r");
		return -EIO;
	} else {
		print_hex_dump(DEBUG_INFO, "<Client> keyboard report: \r\n", 0, 16, 0, (uint8_t *)&button_report, sizeof(button_report), false);
	}

	return result;
}
#endif

/*
    Send local data to USB host through IN Token, this function called by each USB SOF Frame
    @cb_send: callback for send function, the data is handled by API if return true
	@frame: usb frame no
    @return: ZERO: success; -ENODATA: nothing to send; Other value: falied code
*/
int8_t client_intf_send(cb_client_func_data_send cb_send, uint16_t frame)
{
	client_controller_t *cc = &g_client_controller;
	int8_t result = -ENODATA;

	if (!CC_INIT(cc)) {
		return -EIO;
	}

	if (CC_TCH_READY(cc)) {
		result = client_touch_send(cb_send, frame);
		if (0 == result) {
			CC_SET_TOUCH_READY(cc, false);
		}
	} 
#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER_KEYBOARD	
	else if (CC_BTN_READY(cc)) {
		result = client_button_send(cb_send, frame);
		if (0 == result) {
			CC_SET_BUTTON_READY(cc, false);
		}
	}
#endif

	return result;
}

void client_intf_listener(void *msg)
{
	mxt_bus_listener(msg);
}
#endif

int8_t client_intf_init(void /*bus_interface_t*/* intf, cb_client_func_data_send cb_send)
{
	client_controller_t *cc = &g_client_controller;
	bus_interface_t *bus = (bus_interface_t *)intf;
	int8_t ret;

	if (CC_INIT(cc)) {
		return -ERR_DENIED;
	}

	cc->bus = intf;
	cc->cb_send = cb_send;
	if (bus->cb_get_addr) {
		cc->addr = bus->cb_get_addr(bus->dbc);
	}

	ret = mxt_initialize(cc);
	if (ret) {
		mxt_remove();
		ret = -ERR_IO;
	} else {
		CC_SET_STATUS(cc, STATUS_INIT);
		mxt_register_touch_callback(client_touch_call_event);
#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER_KEYBOARD
		mxt_register_button_callback(client_button_call_event);
#endif
	}

	return ret;
}

void client_intf_deinit(void)
{
	client_controller_t *cc = &g_client_controller;
    
	if (!CC_INIT(cc)) {
		return;
	}

	CC_SET_STATUS(cc, STATUS_INVALID);
	mxt_register_touch_callback(NULL);
#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER_KEYBOARD
	mxt_register_button_callback(NULL);
#endif
	cc->bus = NULL;
	cc->cb_send = NULL;

	mxt_remove();
}

bool client_chg_active(void)
{
	client_controller_t *cc = &g_client_controller;
    bus_interface_t *bus = cc->bus;
	bool active = false;

	if (bus && bus->cb_get_chg_active) {
		active = bus->cb_get_chg_active(bus->dbc);
	}

	return active;
}

void client_intf_process(void)
{
	client_controller_t *cc = &g_client_controller;

	if (!CC_INIT(cc)) {
		return;
	}

	if (client_chg_active()) {
		mxt_interrupt();
	}
}

// set reset pin for hardware reset
void client_reset_set(bool assert)
{
	board_set_gpio_level(GP_RST, GPIO_DIRECTION_OUT, assert? false: true);
}