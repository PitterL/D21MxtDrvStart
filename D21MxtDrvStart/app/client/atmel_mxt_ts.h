/*
 * atmel_mxt_ts.h
 *
 * Created: 30/08/2019 16:48:12
 *  Author: A18425
 */ 

#ifndef __ATMEL_MXT_TS_H
#define __ATMEL_MXT_TS_H

#include <util/types.h>

/*************************************************************************************
 ***********************************Modify Note***************************************
 If the project has keys, you need to define the macro TOUCH_KEY.
 If the IC you used is an old part, T44 maybe not existed, you need to define T44_NONE;
 and T100 maybe not existed, you need to define T9_OBJECT.
 *************************************************************************************/
// used for touch screen, if there're touch keys only, the macro can be disabled 
#define CONFIG_OBJECT_T6
#define CONFIG_OBJECT_T7
#define CONFIG_OBJECT_T9           // used for old IC using T9 for touch screen reporting points
#define CONFIG_OBJECT_T100
// #define CONFIG_OBJECT_SCREEN_STATUS	// T100 Screen Status
#ifdef USB_COMPOSITED_DEVICE_HID_DIGITIZER_KEYBOARD
#define CONFIG_OBJECT_T15          // used for touch keys
#endif
#define CONFIG_OBJECT_T44			// Message count
// #define CONFIG_OBJECT_T25
// #define CONFIG_OBJECT_T10

//#define CONFIG_MXT_SECOND_TOUCH        // used for the second touch instance         
//#define CONFIG_MXT_HA_SEQNUM            // used for function safety
// used for self test in the host including pin fault, signal limit and avdd present
// T10 and T25 are all implemented in code and will be selected by the object information, 
// but you can select one of them according to your IC type to save code size
//#define CONFIG_MXT_SELFTEST

#define CONFIG_MXT_BOOT  // used for quit bootloader after power up
// #define CONFIG_MXT_CFG_UPGRADE      // used for upgrade config
// #define CONFIG_MXT_BOOT_FW_UPGRADE	// used for firmwre upgrade support
#define CONFIG_MXT_POR_POLLING	// used polling chg for POR waiting

#if defined(CONFIG_OBJECT_T44) || defined(OBJECT_T144) 
#define CONFIG_MXT_MSG_COUNT
#endif

#if defined(CONFIG_OBJECT_T9) || defined(CONFIG_OBJECT_T100) 
#define CONFIG_MXT_TOUCH_OBJECT
#endif

#if defined(CONFIG_OBJECT_T15)
#define CONFIG_MXT_KEY_OBJECT
#endif

#if defined(CONFIG_OBJECT_T10) || defined(CONFIG_OBJECT_T25) 
#define CONFIG_MXT_SELFTEST
#endif

//#define DEBUG_INFO

#include "client_intf.h"

/* Registers */
#define MXT_OBJECT_START	0x07
#define MXT_OBJECT_SIZE		6
#define MXT_INFO_CHECKSUM_SIZE	3
/*************************************************************************************
 ***********************************Modify Note***************************************
 You may need to modify MXT_MAX_BLOCK_WRITE(the maximum number of data I2C write one
 time can do) according to the CPU capability.
 You may need to modify the buffer of MAX_EACH_MSG_SIZE, you may need to read more messages
 one time. You can only read a message one time with the value 16. If you need to 
 modify this value, please contact the driver provider.
 *************************************************************************************/
#define MXT_MAX_BLOCK_WRITE	255

#define MAX_MESSAGE_FIFO_SIZE 11
#define MAX_TABLE_COUNT_ONE_CYCLE 20
#define MAX_EACH_MSG_SIZE (MAX_MESSAGE_FIFO_SIZE + (sizeof(struct mxt_object) * MAX_TABLE_COUNT_ONE_CYCLE)) 

/* Object types */
#define MXT_GEN_MESSAGE_T5		5
#define MXT_GEN_COMMAND_T6		6
#define MXT_GEN_POWER_T7		7
#define MXT_GEN_ACQUIRE_T8		8
#define MXT_TOUCH_MULTI_T9		9
#define MXT_SPT_SELFTESTCONTROL_T10	10
#define MXT_TOUCH_KEYARRAY_T15		15
#define MXT_SPT_COMMSCONFIG_T18		18
#define MXT_SPT_GPIOPWM_T19		19
#define MXT_SPT_SELFTEST_T25		25
#define MXT_SPT_USERDATA_T38		38
#define MXT_SPT_DIGITIZER_T43		43
#define MXT_SPT_SERIALDATACOMMAND_T68	68
#define MXT_TOUCH_MULTITOUCHSCREEN_T100 100
#define MXT_SPT_DATACONTAINER_T117		117
#define MXT_SPT_MESSAGECOUNT_T44	44
#define MXT_SPT_DYNAMICCONFIGURATIONCONTAINER_T71 71
#define MXT_PROCI_KEYTHRESHOLD_T14 14
#define MXT_SPT_MESSAGECOUNT_T144  144

/* MXT_GEN_MESSAGE_T5 object */
#define MXT_RPTID_NOMSG		0xff
#define MXT_RPTID_RVSD		0x00

/* MXT_GEN_COMMAND_T6 field */
#define MXT_COMMAND_RESET	0
#define MXT_COMMAND_BACKUPNV	1
#define MXT_COMMAND_CALIBRATE	2
#define MXT_COMMAND_REPORTALL	3
#define MXT_COMMAND_DIAGNOSTIC	5

/* Define for T6 status byte */
#define MXT_T6_STATUS_RESET	BIT(7)
#define MXT_T6_STATUS_OFL	BIT(6)
#define MXT_T6_STATUS_SIGERR	BIT(5)
#define MXT_T6_STATUS_CAL	BIT(4)
#define MXT_T6_STATUS_CFGERR	BIT(3)
#define MXT_T6_STATUS_COMSERR	BIT(2)

/*************************************************************************************
 ***********************************Modify Note***************************************
 There're some structures that need to be packed. You may need to modify the packed
 key word according to the compiler.
 *************************************************************************************/
/* MXT_GEN_POWER_T7 field */
struct t7_config {
	u8 idle;
	u8 active;
} __attribute__((__packed__));

#define MXT_POWER_CFG_RUN		0
#define MXT_POWER_CFG_DEEPSLEEP		1

/* MXT_SPT_COMMSCONFIG_T18 */
#define MXT_COMMS_CTRL		0
#define MXT_COMMS_CMD		1
#define MXT_COMMS_RETRIGEN      BIT(6)

/* Define for MXT_GEN_COMMAND_T6 */
#define MXT_BOOT_VALUE		0xa5
#define MXT_RESET_VALUE		0x01
#define MXT_BACKUP_VALUE	0x55
#define MXT_BACKUP_W_STOP	0x33


#define MXT_TOUCH_TYPE_UNKNOWN		0
#define MXT_TOUCH_DETECT	BIT(7)

#ifdef CONFIG_OBJECT_T9
/* MXT_TOUCH_MULTI_T9 field */
#define MXT_T9_CTRL		0
#define MXT_T9_XSIZE		3
#define MXT_T9_YSIZE		4
#define MXT_T9_ORIENT		9
#define MXT_T9_RANGE		18

/* MXT_TOUCH_MULTI_T9 status */
#define MXT_T9_UNGRIP		BIT(0)
#define MXT_T9_SUPPRESS		BIT(1)
#define MXT_T9_AMP		    BIT(2)
#define MXT_T9_VECTOR		BIT(3)
#define MXT_T9_MOVE		    BIT(4)
#define MXT_T9_RELEASE		BIT(5)
#define MXT_T9_PRESS		BIT(6)
#define MXT_T9_DETECT		BIT(7)

struct t9_range {
	u16 x;
	u16 y;
} __attribute__((__packed__));

/* MXT_TOUCH_MULTI_T9 orient */
#define MXT_T9_ORIENT_SWITCH	BIT(0)
#define MXT_T9_ORIENT_INVERTX	BIT(1)
#define MXT_T9_ORIENT_INVERTY	BIT(2)

#endif

#ifdef CONFIG_OBJECT_T100
/* T100 Multiple Touch Touchscreen */
#define MXT_T100_CTRL		0
#define MXT_T100_CFG1		1
#define MXT_T100_XSIZE		9
#define MXT_T100_XRANGE		13
#define MXT_T100_YSIZE		20
#define MXT_T100_YRANGE		24
#define MXT_RSVD_RPTIDS		2
#define MXT_MIN_RPTID_SEC	18

#define MXT_T100_CFG_SWITCHXY	BIT(5)
#define MXT_T100_CFG_INVERTY	BIT(6)
#define MXT_T100_CFG_INVERTX	BIT(7)

#define MXT_T100_DETECT		BIT(7)
#define MXT_T100_TYPE_MASK	0x70
#define MXT_T100_ENABLE_BIT_MASK	0x01
#define MXT_T100_EVENT_MASK	0x0F

enum t100_type {
	MXT_T100_TYPE_UNKNOWN = MXT_TOUCH_TYPE_UNKNOWN,
	MXT_T100_TYPE_FINGER		= 1,
	MXT_T100_TYPE_PASSIVE_STYLUS	= 2,
	MXT_T100_TYPE_ACTIVE_STYLUS	= 3,
	MXT_T100_TYPE_HOVERING_FINGER	= 4,
	MXT_T100_TYPE_GLOVE		= 5,
	MXT_T100_TYPE_LARGE_TOUCH	= 6,
};

#endif

/* MXT_TOUCH_KEYARRAY_T15 */
#define MXT_T15_CTRL		0
#define MXT_T15_XSIZE		3
#define MXT_T15_YSIZE		4
#define MXT_T15_MAX_INS     2
#define MXT_T15_ENABLE_BIT_MASK	0x01

/* MXT_SPT_SELFTEST_T25 or MXT_SPT_SELFTESTCONTROL_T10 */
#define MXT_SELFTEST_CTRL		0
#define MXT_SELFTEST_CMD		1
#define MXT_T10_TEST_ALL	    0x3E
#define MXT_T25_TEST_ALL	    0xFE

/* Delay times */
#define MXT_BACKUP_TIME		50	/* msec */
#define MXT_RESET_GPIO_TIME	20	/* msec */
#define MXT_RESET_INVALID_CHG	1000	/* msec */
#define MXT_RESET_TIME		200	/* msec */
#define MXT_RESET_CHG_CHECK_TIME	20	/* msec */
#define MXT_RESET_TIMEOUT	3000	/* msec */
#define MXT_CRC_TIMEOUT		1000	/* msec */
#define MXT_FW_FLASH_TIME	1000	/* msec */
#define MXT_FW_RESET_TIME	3000	/* msec */
#define MXT_FW_CHG_TIMEOUT	300	/* msec */
#define MXT_BOOTLOADER_WAIT	3000	/* msec */
#define MXT_SELFTEST_TIME	50	/* msec */

/* Command to unlock bootloader */
#define MXT_UNLOCK_CMD_MSB	0xaa
#define MXT_UNLOCK_CMD_LSB	0xdc

/* Bootloader mode status */
#define MXT_WAITING_BOOTLOAD_CMD	0xc0	/* valid 7 6 bit only */
#define MXT_WAITING_FRAME_DATA	0x80	/* valid 7 6 bit only */
#define MXT_FRAME_CRC_CHECK	0x02
#define MXT_FRAME_CRC_FAIL	0x03
#define MXT_FRAME_CRC_PASS	0x04
#define MXT_APP_CRC_FAIL	0x40	/* valid 7 8 bit only */
#define MXT_BOOT_STATUS_MASK	0x3f
#define MXT_BOOT_EXTENDED_ID	BIT(5)
#define MXT_BOOT_ID_MASK	0x1f

typedef void (*object_button_call_event)(u8 id, bool pressed);
typedef void (*object_screen_call_event)(u8 id, u8 status, u8 numtouch, u8 area, u8 atch, u8 intarea);
typedef void (*object_touch_call_event)(u8 id, u8 status, u16 x, u16 y, u8 type, u8 area, u8 amplitude);

/* Security content */
struct mxt_crc {
	u8 txseq_num;
};

struct mxt_info {
	u8 family_id;
	u8 variant_id;
	u8 version;
	u8 build;
	u8 matrix_xsize;
	u8 matrix_ysize;
	u8 object_num;
};

struct mxt_object {
	u8 type;
	u16 start_address;
	u8 size_minus_one;
	u8 instances_minus_one;
	u8 num_report_ids;
} __attribute__((__packed__));

struct crc_control {
    u32 start_off;
	u32 end_off;
	u8 last_data;
	bool last_odd;
	bool data_end;	
} __attribute__((__packed__));

// self test will use T10 or T25, it's impossible to have 2 objects together
struct self_test_object_info {
	union {
		u16 T10_address;
		u16 T25_address;
		u16 address;
	};
	
	union {
		u8 T10_reportid_min;
		u8 T25_reportid_min;
		u8 reportid_min;
	};

	u8 obj_id;
};

// touch object will use T9 or T100, it's impossible to have 2 objects together
struct touch_object_info {
	union {
		u16 T9_address;
		u16 T100_address;
		u16 address;
	};
	
	union {
		u8 T9_reportid_min;
		u8 T100_reportid_min;
		u8 reportid_min;
	};
	
	union {
		u8 T9_reportid_max;
		u8 T100_reportid_max;
		u8 reportid_max;
	};

	u8 obj_id;
};

// message count object will use T44 or T144, it's impossible to have 2 objects together
struct message_count_info {
	union {
		u16 T144_address;
		u16 T44_address;
		u16 address;
	};

	/* message count size of T44/ 144 */
	u8 msg_count_size;
	u8 obj_id;
};

#ifdef CONFIG_MXT_BOOT_FW_UPGRADE
// 位于 <linux/firmware.h>
typedef struct firmware {
    const u8 *data;         // 指向固件数据的指针（只读）
	size_t size;            // 固件数据的字节大小
	uint32_t info_crc;
} firmware_t;
#endif

/* Each client has this additional data */
struct mxt_data {
	void *client;
	struct mxt_info info;

#ifdef CONFIG_MXT_HA_SEQNUM
	struct mxt_crc msg_num;
	bool crc_enabled;
#endif	
	u8 irq;
	u16 max_x;
	u16 max_y;
#ifdef CONFIG_MXT_BOOT
	bool in_bootloader;
#endif
	u8 max_reportid;
	uu32_t config_crc;
	uu32_t info_crc;
	u8 bootloader_addr;
	u8 msg_buf[MAX_EACH_MSG_SIZE];
	u8 num_touchids;

	const u8 *cfg_data;
	u16 cfg_length;
	
	/* Cached parameters from object table */
#ifdef CONFIG_MXT_MSG_COUNT
	struct message_count_info msg_cnt_info;
#else
	u8 last_message_count;
#endif
	u16 T5_address;
	u8 T5_msg_size;
#ifdef CONFIG_OBJECT_T6
	u16 T6_address;
	u8 T6_reportid;
	u8 t6_status;
#endif
#ifdef CONFIG_OBJECT_T7
	u16 T7_address;
	struct t7_config t7_cfg;
	bool use_retrigen_workaround;
#endif
#ifdef CONFIG_MXT_TOUCH_OBJECT
    struct touch_object_info tch_obj_info;
	object_touch_call_event touch_event;
#ifdef CONFIG_OBJECT_SCREEN_STATUS
	object_screen_call_event screen_event;
#endif
#ifdef CONFIG_MXT_SECOND_TOUCH
	/* Cached instance parameter */
	u8 T100_instances;
	u16 T100_size;
#endif
#endif 
#ifdef CONFIG_OBJECT_T15
	u16 T15_address;
	u8 T15_size;
	u8 T15_reportid_min;
	u8 T15_reportid_max;
	    
	u8 t15_num_keys_inst0;
	u8 t15_num_keys_all;

	integer_size_t t15_keystatus;
	object_button_call_event button_event;
#endif
#ifdef OBJECT_T18
	u16 T18_address;
#endif
#ifdef OBJECT_T19
	u8 T19_reportid;
#endif
#ifdef CONFIG_MXT_CFG_UPGRADE
	u16 T38_address;
	u16 T68_address;
	u16 T117_address;
#endif
#ifdef CONFIG_MXT_SELFTEST
	struct self_test_object_info test_obj_info;
#endif
	/* for reset handling */
	completion_t reset_completion;

	/* for config update handling */
	completion_t crc_completion;

	/* for power up handling */
	completion_t chg_completion;
};

s8 mxt_initialize(void/*client_controller_t*/ *client);
void mxt_remove(void);
void mxt_interrupt(void);
void mxt_bus_listener(/* i2c_msg_t*/void *msg);
void mxt_register_button_callback(object_button_call_event callback);
void mxt_register_touch_callback(object_touch_call_event callback);
void mxt_register_screen_callback(object_screen_call_event callback);

#ifdef CONFIG_MXT_BOOT_FW_UPGRADE
ssint mxt_update_fw_store(const firmware_t *fw);
#endif

#endif /* __ATMEL_MXT_TS_H */