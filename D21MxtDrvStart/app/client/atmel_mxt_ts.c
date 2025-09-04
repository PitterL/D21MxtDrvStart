/*
* Atmel maXTouch Touchscreen driver
*
* Copyright (C) 2019- Microchip Corporation
*
* Author: Rocup Wan <rocup.wan@microchip.com>
*
* This program is free software; you can redistribute  it and/or modify it
* under  the terms of  the GNU General  Public License as published by the
* Free Software Foundation;  either version 2 of the  License, or (at your
* option) any later version.
*
*/
#define DRIVER_VERSION_NUMBER "0.15"

#include <string.h>
#include <hal/i2c.h>
#include "include/asm-generic/errno.h"         /* use the error type */
#include "atmel_mxt_ts.h"
#include <util/logging.h>

/* maxtouch data read from IC or need to be initialized */
static struct mxt_data g_mxt_data;

#ifdef CONFIG_MXT_HA_SEQNUM
static ssint mxt_resync_comm(struct mxt_data *data);
#endif

static size_t mxt_obj_size(const struct mxt_object *obj)
{
	return obj->size_minus_one + 1;
}

static size_t mxt_obj_instances(const struct mxt_object *obj)
{
	return obj->instances_minus_one + 1;
}

#ifdef CONFIG_MXT_BOOT
static ssint mxt_lookup_bootloader_address(struct mxt_data *data, bool retry)
{
	u8 appmode = client_app_addr(data->client);
	u8 bootloader;
	u8 family_id = data->info.family_id;

	switch (appmode) {
	case 0x4a:
	case 0x4b:
		/* Chips after 1664S use different scheme */
		if (retry || family_id >= 0xa2) {
			bootloader = appmode - 0x24;
			break;
		}
		/* Fall through for normal case */
	case 0x4c:
	case 0x4d:
	case 0x5a:
	case 0x5b:
		bootloader = appmode - 0x26;
		break;

	default:
		dev_err("Appmode i2c address %02x not found\n", appmode);
		return -EINVAL;
	}

	data->bootloader_addr = bootloader;
	return 0;
}

static ssint mxt_probe_bootloader(struct mxt_data *data, bool alt_address)
{
	ssint error;
	u8 buf[3];
	bool crc_failure, extended_id;

	error = mxt_lookup_bootloader_address(data, alt_address);
	if (error)
		return error;

	/* Check bootloader status and version information */
	error = mxt_bootloader_read(data->client, data->bootloader_addr, buf, sizeof(buf));
	if (error)
		return error;

	crc_failure = (buf[0] & ~MXT_BOOT_STATUS_MASK) == MXT_APP_CRC_FAIL;
	extended_id = buf[0] & MXT_BOOT_EXTENDED_ID;

	dev_info("Found bootloader addr:%02x ID:%u%s%u%s\n",
		 data->bootloader_addr,
		 extended_id ? (buf[1] & MXT_BOOT_ID_MASK) : buf[0],
		 extended_id ? " version:" : "",
		 extended_id ? buf[2] : 0,
		 crc_failure ? ", APP_CRC_FAIL" : "");

	return 0;
}

#ifdef CONFIG_MXT_BOOT_FW_UPGRADE
static u8 mxt_get_bootloader_version(struct mxt_data *data, u8 val)
{
	u8 buf[3];

	if (val & MXT_BOOT_EXTENDED_ID) {
		if (mxt_bootloader_read(data->client, data->bootloader_addr, &buf[0], 3) != 0) {
			dev_err("%s: i2c failure\n", __func__);
			return val;
		}

		dev_dbg("Bootloader ID:%d Version:%d\n", buf[1], buf[2]);

		return buf[0];
	} else {
		dev_dbg("Bootloader ID:%d\n", val & MXT_BOOT_ID_MASK);

		return val;
	}
}

static ssint mxt_check_bootloader(struct mxt_data *data, u8 state,
				bool wait)
{
	u8 val;
	ssint ret;

recheck:
	if (wait) {
		/*
		 * In application update mode, the interrupt
		 * line signals state transitions. We must wait for the
		 * CHG assertion before reading the status byte.
		 * Once the status byte has been read, the line is deasserted.
		 */
		ret = mxt_wait_for_chg_active(MXT_FW_CHG_TIMEOUT);
		if (ret) {
			/*
			 * TODO: handle -ERESTARTSYS better by terminating
			 * fw update process before returning to userspace
			 * by writing length 0x000 to device (iff we are in
			 * WAITING_FRAME_DATA state).
			 */
			dev_err("Update wait error %d\n", ret);
			return ret;
		}
	}

	ret = mxt_bootloader_read(data->client, data->bootloader_addr, &val, 1);
	if (ret)
		return ret;

	if (state == MXT_WAITING_BOOTLOAD_CMD)
		val = mxt_get_bootloader_version(data, val);

	switch (state) {
	case MXT_WAITING_BOOTLOAD_CMD:
	case MXT_WAITING_FRAME_DATA:
	case MXT_APP_CRC_FAIL:
		val &= ~MXT_BOOT_STATUS_MASK;
		break;
	case MXT_FRAME_CRC_PASS:
		if (val == MXT_FRAME_CRC_CHECK) {
			goto recheck;
		} else if (val == MXT_FRAME_CRC_FAIL) {
			dev_err("Bootloader CRC fail\n");
			return -EINVAL;
		}
		break;
	default:
		return -EINVAL;
	}

	if (val != state) {
		dev_err("Invalid bootloader state %02X != %02X\n",
			val, state);
		return -EINVAL;
	}

	return 0;
}
#endif

ssint mxt_send_bootloader_cmd(struct mxt_data *data, bool unlock)
{
	ssint ret;
	u8 buf[2];

	if (unlock) {
		buf[0] = MXT_UNLOCK_CMD_LSB;
		buf[1] = MXT_UNLOCK_CMD_MSB;
	} else {           /* non-zero and not unlock value, used to quit the bootloader mode */
		buf[0] = 0x01;
		buf[1] = 0x01;
	}

	ret = mxt_bootloader_write(data->client, data->bootloader_addr, buf, 2);
	if (ret)
		return ret;

	return 0;
}
#endif

ssint mxt_read_reg(struct mxt_data *data, u16 reg, u16 len, void *val)
{
	void *client = data->client;

	if (!client) {
		return -EIO;
	}

#ifdef CONFIG_MXT_HA_SEQNUM
	u8 flag = 0;

	if (data->crc_enabled) {
		flag = F_R_SEQ;
		if (reg == data->T5_address || reg == data->msg_cnt_info.address) {
			flag |= F_R_CRC;
		}

		return __mxt_read_reg_crc(client, reg, len, val, data, flag);
	} else 
#endif	
	{
		return __mxt_read_reg(client, reg, len, val);
	}
}

static ssint mxt_write_reg(struct mxt_data *data, u16 reg, u16 length,
	const void *val)
{
	void *client = data->client;

	if (!client) {
		return -EIO;
	}

#ifdef CONFIG_MXT_HA_SEQNUM
	if (data->crc_enabled) {
		return __mxt_write_reg_crc(client, reg, length, val, data);
	} else 
#endif	
	{
		return __mxt_write_reg(client, reg, length, val);
	}
}

#ifdef CONFIG_OBJECT_T6
static void mxt_proc_t6_messages(struct mxt_data *data, u8 *msg)
{
	u8 status = msg[1];
	uu32_t crc;

	crc.val[0] = msg[2];
	crc.val[1] = msg[3];
	crc.val[2] = msg[4];
	crc.val[3] = 0;

	if (crc.value != data->config_crc.value) {
		data->config_crc.value = crc.value;
		dev_info("T6 Config Checksum: %06X\n", crc);
	}

	COMPLETE(data->crc_completion);

	/* Detect reset */
	if (status & MXT_T6_STATUS_RESET) {
		COMPLETE(data->reset_completion);
	}

	/* Output debug if status has changed */
	if (status != data->t6_status)
		dev_info("T6 Status %02X%s%s%s%s%s%s%s\n",
			status,
			status == 0 ? " OK" : "",
			status & MXT_T6_STATUS_RESET ? " RESET" : "",
			status & MXT_T6_STATUS_OFL ? " OFL" : "",
			status & MXT_T6_STATUS_SIGERR ? " SIGERR" : "",
			status & MXT_T6_STATUS_CAL ? " CAL" : "",
			status & MXT_T6_STATUS_CFGERR ? " CFGERR" : "",
			status & MXT_T6_STATUS_COMSERR ? " COMSERR" : "");

#ifdef CONFIG_MXT_HA_SEQNUM
	if (status & MXT_T6_STATUS_COMSERR) {
		dev_err("T6 COMSERR Error, Seqnum(%d)\n", data->msg_num.txseq_num);
	}
#endif

	/* Save current status */
	data->t6_status = status;
}
#endif

#ifdef CONFIG_OBJECT_T9
static void mxt_proc_t9_message(struct mxt_data *data, u8 *message)
{
	u8 id;
	u8 status;
	u16 x, y;
	u8 type = MXT_TOUCH_TYPE_UNKNOWN;
	u8 area;
	u8 amplitude;

	id = message[0] - data->tch_obj_info.reportid_min;
	status = message[1];
	x = (message[2] << 4) | ((message[4] >> 4) & 0xf);
	y = (message[3] << 4) | ((message[4] & 0xf));

	/* Handle 10/12 bit switching */
	if (data->max_x < 1024)
		x >>= 2;
	if (data->max_y < 1024)
		y >>= 2;

	area = message[5];
	amplitude = message[6];

	dev_dbg(
		"[%u] %c%c%c%c%c%c%c%c x: %5u y: %5u\n",
		id,
		(status & MXT_T9_DETECT) ? 'D' : '.',
		(status & MXT_T9_PRESS) ? 'P' : '.',
		(status & MXT_T9_RELEASE) ? 'R' : '.',
		(status & MXT_T9_MOVE) ? 'M' : '.',
		(status & MXT_T9_VECTOR) ? 'V' : '.',
		(status & MXT_T9_AMP) ? 'A' : '.',
		(status & MXT_T9_SUPPRESS) ? 'S' : '.',
		(status & MXT_T9_UNGRIP) ? 'U' : '.',
		x, y);

	if (status & MXT_T9_DETECT) {
		/*
		 * Multiple bits may be set if the host is slow to read
		 * the status messages, indicating all the events that
		 * have happened.
		 */
		if (status & MXT_T9_RELEASE) {
			dev_dbg("Touch id[%u] release\n", id);

			/* report type and status */
			if (data->touch_event) {
				data->touch_event(id, 0, x, y, type, 0, 0);
			}
		}

        dev_dbg("Touch id[%u] status:%02X x:%u y:%u \n", id, status, x, y);

	} else {
		/* Touch no longer active, close out slot */
		dev_dbg("Touch id[%u] release\n", id);
	}

	/* report type event and coordinate */
	if (data->touch_event) {
		data->touch_event(id, status, x, y, type, area, amplitude);
	}
}
#endif

#ifdef CONFIG_OBJECT_T100
#ifdef CONFIG_OBJECT_SCREEN_STATUS
static void mxt_proc_t100_scr_message(struct mxt_data *data, u8 *message)
{
	s8 id;
	u8 status;
	u8 numtouch;
	u8 area;
	u8 atch;
	u8 intarea;
	
	id = message[0] - data->tch_obj_info.reportid_min;
	if (id > MXT_RSVD_RPTIDS)
		return;
	
	// Screen message
	if (id == 0) {
		status = message[1];
		numtouch = message[2];
		area = message[3];
		atch = message[4];
		intarea = message[5];

		dev_dbg("scr:[%d] status:%x numtouch:%d area:%d atch:%d intarea:%d\n",
			id, status, numtouch, area, intarea);

		if (data->screen_event) {
			data->screen_event((u8)id, status, numtouch, area, atch, intarea);
		}
	}
}
#endif

static void mxt_proc_t100_message(struct mxt_data *data, u8 *message)
{
	s8 id = 0;
	// u8 event;
	u8 status;
	u16 x, y;
	u8 type = 0;
	u8 area;
	u8 amplitude;
	
#ifdef CONFIG_MXT_SECOND_TOUCH
    u8 id_sec = 0;
#endif

	id = message[0] - data->tch_obj_info.reportid_min - MXT_RSVD_RPTIDS;

	/* ignore SCRSTATUS events */
	if (id < 0)
		return;
		
#ifdef CONFIG_MXT_SECOND_TOUCH
	if (id >= MXT_MIN_RPTID_SEC) {
		id_sec = (message[0] - data->tch_obj_info.reportid_min - MXT_MIN_RPTID_SEC -
		MXT_RSVD_RPTIDS);
	}

	/* Skip SCRSTATUS events */
	if (id_sec < 0)
	    return;
#endif

	status = message[1];
	// event = status & MXT_T100_EVENT_MASK;
	x = message[2] + (message[3] << 8);
	y = message[4] + (message[5] << 8);

	if (status & MXT_T100_DETECT) {
		type = (status & MXT_T100_TYPE_MASK) >> 4;

		switch (type) {
		case MXT_T100_TYPE_HOVERING_FINGER:
		case MXT_T100_TYPE_FINGER:
		case MXT_T100_TYPE_GLOVE:
		case MXT_T100_TYPE_PASSIVE_STYLUS:
		case MXT_T100_TYPE_ACTIVE_STYLUS:
			break;

		case MXT_T100_TYPE_LARGE_TOUCH:
			/* Ignore suppressed touch */
			break;

		default:
			dev_dbg("Unexpected T100 type\n");
			return;
		}
	}

	/* 
		Note: the offset in message of area and amplitude are depends on config 
		we just assume it's byte 6/7 here
	*/

	area = message[6];
	amplitude = message[7];
	dev_dbg("id:[%d] type:%u x:%u y:%u a:%02X p:%02X\n",
		id, type, x, y, area, amplitude);

	if (data->touch_event) {
		data->touch_event((u8)id, status, x, y, type, area, amplitude);
	}
}
#endif

#ifdef CONFIG_OBJECT_T15
static void mxt_proc_t15_messages(struct mxt_data *data, u8 *msg)
{
	u8 key;
	bool curr_state, new_state;
	integer_size_t keystates = *(integer_size_t *)(msg + 2);
	s8 id = msg[0] - data->T15_reportid_min;
	
	// the second instance will shift the key states with the key number of the first instance
	if(id) {
	    keystates <<= data->t15_num_keys_inst0;
	}

	dev_dbg("T15 keystatus: state %X old state %X\n", keystates, data->t15_keystatus);

	for (key = 0; key < data->t15_num_keys_all; key++) {
		curr_state = TEST_BIT(data->t15_keystatus, key);
		new_state = TEST_BIT(keystates, key);

		if (!curr_state && new_state) {
			data->t15_keystatus |= (1U << key);
			if (data->button_event) {
				dev_dbg("<MXT> T15 key %d: %u\n", key, true);
				data->button_event(key, true);
			}
		} else if (curr_state && !new_state) {			
			data->t15_keystatus &= ~(1U << key);
			if (data->button_event) {
				dev_dbg("<MXT> T15 key %d: %u\n", key, false);
				data->button_event(key, false);
			}
		}
	}
}
#endif

#ifdef CONFIG_OBJECT_T10
static void mxt_proc_t10_messages(struct mxt_data *data, u8 *msg)
{
	u8 status = msg[1];
	u8 cmd = msg[2];
	const char *info = "";

	/*
		Status:
			0x31: All on-demand tests has passed
			0x32: An on demand test has failed
			0x3F: The test code supplied in the CMD field is not associated with a valid test
			0x11: All POST tests have completed successfully
			0x12: A POST test has failed
			0x21: All BIST tests have completed successfully
			0x22: A BIST testd has failed
			0x23: BIST test cycle overrun
		CMD:
			2: Clock Related tests
			3: Flash Memory tests
			4: RAM memory tests
			5: CTE tests
			6: Signal Limit tests
			7: Power-related tests
			8: Pin Fault tests:
				The test failed becasue of pin fault. THe INFO fields indicated the first pin fault that was
					detected.Note that if the initial pin fault test fails, then the Self Test T25 object will
					generate a message with this result code on reset
					SEQ_NUM:
						0x01: Driven Ground
						0x02: Driven Hight
						0x03: Walking 1
						0x04: Walking 0
						0x07: Initial High Voltage
					X_PIN:
					Y_PIN:
						the number of the pin + 1(e.g. value 3 will mean X2)
						Both ZERO: DS pin
	*/
	switch(status)	{
		case 0x31:
			info = "PASS: ";
			break;
		case 0x32:
			info = "Failed: ";
			break;
		case 0x3F:
			info = "Un-Supported: ";
			break;
		case 0x11:
			info = "POST PASS: ";
			break;
		case 0x12:
			info = "POST Failed: ";
			break;
		case 0x21:
			info = "BIST PASS: ";
			break;
		case 0x22:
			info = "BIST Failed: ";
			break;
		case 0x23:
			info = "BIST overrun: ";
			break;
		default:
			info = "Unknown: ";
	}
	dev_info("T10 Status %2x  Info: %02s\n", status, info);

	switch(cmd) {
		case 2:
			info = "Clock Related tests \n";
			break;
		case 3:
			info = "Flash Memory tests \n";
			break;
		case 4:
			info = "RAM Memory tests \n";
			break;
		case 5:
			info = "CTE tests\n";
			break;
		case 6:
			info = "Signal Limit tests \n";
			break;
		case 7:
			info = "Power-related tests \n";
			break;
		// if you need to get the detail message of pin fault, you should use the message from msg[3] to show
		case 8:
			info = "Pin Fault tests \n";
			break;
		default:
			info = "\n";
	}
	
	dev_info("T10 test group failure: %2x  Info: %02s\n", cmd, info);
}
#endif

#ifdef OBJECT_T25
static void mxt_proc_t25_messages(struct mxt_data *data, u8 *msg)
{
	u8 status = msg[1];
	const char *info = "";

	/*
		T25 message:
			0xFE: All tests passed
			0xFD: The test code supplied in the CMD field is not associated with a valid test
			0x01: Avdd is not present.The failure is reported to the host every 200ms
			0x12: The test failed becasue of pin fault. THe INFO fields indicated the first pin fault that was
					detected.Note that if the initial pin fault test fails, then the Self Test T25 object will
					generate a message with this result code on reset
					SEQ_NUM:
						0x01: Driven Ground
						0x02: Driven Hight
						0x03: Walking 1
						0x04: Walking 0
						0x07: Initial High Voltage
					X_PIN:
					Y_PIN:
						the number of the pin + 1(e.g. value 3 will mean X2)
						Both ZERO: DS pin
			0x17: The test failed because of a signal limit fault.
	*/

	switch(status) {
		case 0xFE:
			info = "PASS\n";
			break;
		case 0xFD:
			info = "Un-Supported\n";
			break;
		case 0x1:
			info = "AVDD is not present\n";
			break;
		// if you need to get the detail message of pin fault, you should use the message from msg[2] to show
		case 0x12:     
			info = "Pin fault\n";
			break;
		case 0x17:
			info = "Signal limit fault\n";
			break;
		default:
		info = "Unknown: ";
	}

	dev_info("T25 Status %02X Info: %02s\n", status, info);
}
#endif

#ifdef CONFIG_MXT_SELFTEST
static ssint mxt_set_selftest(struct mxt_data *data, u8 cmd, bool wait)
{
	u16 reg;
	u8 timeout_counter = 0;
	ssint ret;
	u8  val;

    // T25 or T10
    reg = data->test_obj_info.address; 
	if (reg == 0) {
		dev_err("No Selftest Object found");
		return -EEXIST;
	}

	val = cmd;
	ret = mxt_write_reg(data,  reg + MXT_SELFTEST_CMD, sizeof(val), &val);
	if (ret) {
		dev_err("Send Test Command %02x failed\n", cmd);
		return ret;
	}

	if (!wait) {
		return 0;
	}

	do {

		msleep(MXT_SELFTEST_TIME);
		ret = mxt_read_reg(data, reg + MXT_SELFTEST_CMD, 1, &val);
		if (ret) {
			dev_err("Read Test Command %02x failed\n", cmd);
			return ret;
		}

	} while ((val != 0) && (timeout_counter++ <= 100));

	if (timeout_counter > 100) {
		dev_err("Test Command Timeout\n");
		return -ETIMEDOUT;
	}

	return 0;
}
#endif

static ssint mxt_proc_message(struct mxt_data *data, u8 *message)
{
	u8 report_id = message[0];

	if (report_id == MXT_RPTID_NOMSG
#ifdef CONFIG_MXT_SECOND_TOUCH
         || report_id == MXT_RPTID_RVSD
#endif
	) {
		return 0;
	}

	if (false) {
#ifdef CONFIG_OBJECT_T6
	} else if (report_id == data->T6_reportid) {
		mxt_proc_t6_messages(data, message);
#endif
#ifdef CONFIG_MXT_TOUCH_OBJECT
    } else if (report_id >= data->tch_obj_info.reportid_min
		&& report_id <= data->tch_obj_info.reportid_max) {
		if (data->tch_obj_info.obj_id == MXT_TOUCH_MULTI_T9) {
#ifdef CONFIG_OBJECT_T9
			mxt_proc_t9_message(data, message);
#endif
		} else /* if (data->tch_obj_info.obj_id == MXT_TOUCH_MULTI_T100)*/ {
#ifdef CONFIG_OBJECT_T100
#ifdef CONFIG_OBJECT_SCREEN_STATUS
			if (report_id < data->tch_obj_info.reportid_min + MXT_RSVD_RPTIDS) {
				mxt_proc_t100_scr_message(data, message);
			} else
#endif
			{
				mxt_proc_t100_message(data, message);
			}
#endif
		}
#endif
#ifdef CONFIG_MXT_KEY_OBJECT
	} else if (report_id >= data->T15_reportid_min
		   && report_id <= data->T15_reportid_max) {
		mxt_proc_t15_messages(data, message);
#endif
#ifdef CONFIG_MXT_SELFTEST
	} else if (report_id == data->test_obj_info.reportid_min) {
		if (data->test_obj_info.obj_id == MXT_SPT_SELFTEST_T25) {
#ifdef OBJECT_T25
			mxt_proc_t25_messages(data, message);
#endif
		} else /* if (data->test_obj_info.obj_id == MXT_SPT_SELFTESTCONTROL_T10) */ {
#ifdef CONFIG_OBJECT_T10
			mxt_proc_t10_messages(data, message);
#endif
		}
#endif
	}

	print_hex_dump(DEBUG_DBG, "message: ", 0, 16, 0, message, data->T5_msg_size, false);
	
	return 1;
}

static ssint mxt_read_and_process_messages(struct mxt_data *data, u8 count)
{
	ssint ret;
	u8 i;
	u8 num_valid = 0;

	for (i = 0;  i < count; i++) {
		/* Process remaining messages if necessary */
		ret = mxt_read_reg(data, data->T5_address, data->T5_msg_size, data->msg_buf);
		
#ifdef CONFIG_MXT_HA_SEQNUM
		if (ret && data->crc_enabled) {    // read error, try to resync 
			ret = mxt_resync_comm(data);
		}
#endif
			
		if (ret) {
			dev_err("Failed to read %u messages (%d)\n", 1, ret);
			return ret;
		}
	
		ret = mxt_proc_message(data, data->msg_buf);
		if (ret == 1) {
			num_valid++;
		} else {
			dev_dbg("Get: Invalid messages received(%d-%d):\n", count, i);
			print_hex_dump(DEBUG_DBG, "<MXT> msg:", 0, data->T5_msg_size - 1, 0,
				data->msg_buf, data->T5_msg_size - 1, false);
			break;
		}
	}

	/* return number of messages read */
	return num_valid;
}

#ifdef CONFIG_OBJECT_T44
static void mxt_process_messages_t44_t144(struct mxt_data *data)
{
	ssint ret;
	u8 count, num_left;
	
    /* For new HA parts, read only T144 count, otherwise, read T44 */
	/* Read T44 or T144 firstly, they used the same address space */
	ret = mxt_read_reg(data, data->msg_cnt_info.address, data->msg_cnt_info.msg_count_size, data->msg_buf);
	if (ret) {
		dev_err("Failed to read T44 or T144 (%d)\n", ret);

#ifdef CONFIG_MXT_HA_SEQNUM
		// read error, try to resync
		if (data->crc_enabled) {
			// Recovery requires RETRIGEN bit to be enabled in config
			mxt_resync_comm(data);
		}
#endif
		return;
	}

	count = data->msg_buf[0];
 
	/*
	 * This condition may be caused by the CHG line being configured in
	 * Mode 0. It results in unnecessary I2C operations but it is benign.
	 */
	if (count == 0) {
		return;
	} else if (count > data->max_reportid) {
		dev_warn("T44/T144 count %d exceeded max report id %d\n", count, data->max_reportid);
		
#ifdef CONFIG_MXT_HA_SEQNUM		// read data exception, try to resync
		if (data->crc_enabled) {
			// Recovery requires RETRIGEN bit to be enabled in config
			mxt_resync_comm(data);
		}
#endif
	}

	num_left = count;

	/* Process remaining messages if necessary */
	if (num_left) {
		ret = mxt_read_and_process_messages(data, num_left);
		if (ret < 0) {
			return;
		} else if (ret != num_left) {
			dev_warn("Unexpected invalid message\n");
		}
	}

	return;
}
#endif

#ifdef CONFIG_MXT_CFG_UPGRADE
static ssint mxt_process_messages_until_invalid(struct mxt_data *data)
{
	u8 count, read, tries = 2;

	count = data->max_reportid;

	// Read messages until we force an invalid 
	do {
		read = mxt_read_and_process_messages(data, count);
		if (read < count) {
			return 0;
		}
	} while (--tries);

	dev_err("CHG pin isn't cleared\n");
	return -EBUSY;
}
#endif

#ifndef CONFIG_MXT_MSG_COUNT
static void mxt_process_messages(struct mxt_data *data)
{
	s8 total_handled, num_handled;
	u8 count = data->last_message_count;

	if (count < 1 || count > data->max_reportid)
		count = 1;

	/* include final invalid message */
	total_handled = mxt_read_and_process_messages(data, count + 1);
	if (total_handled < 0) {
		return;
	}
	/* if there were invalid messages, then we are done */
	else if (total_handled <= count) {
		goto update_count;
	}

	/* keep reading two msgs until one is invalid or reportid limit */
	do {
		num_handled = mxt_read_and_process_messages(data, 2);
		if (num_handled < 0)
			return;

		total_handled += num_handled;

		if (num_handled < 2)
			break;
	} while (total_handled < data->num_touchids);

update_count:
	data->last_message_count = total_handled;

	return;
}
#endif

void mxt_process_messages_auto(struct mxt_data *data)
{
	if (false) { 
#ifdef CONFIG_MXT_MSG_COUNT
	} else if (data->msg_cnt_info.address) {
	    mxt_process_messages_t44_t144(data);
#else
	} else {
	    mxt_process_messages(data);
#endif
	}
}

void mxt_interrupt(void)
{
	struct mxt_data *data = &g_mxt_data;

	COMPLETE(data->chg_completion);
	
    dev_dbg("interrupt\n");

#ifdef CONFIG_MXT_BOOT
	if (data->in_bootloader) {
		return;
	}
#endif

	mxt_process_messages_auto(data);
}

static void mxt_calc_crc24(u32 *crc, u8 firstbyte, u8 secondbyte)
{
	static const u32 crcpoly = 0x80001B;
	u32 result;
	u32 data_word;

	data_word = ((u16)secondbyte << 8) | firstbyte;
	result = ((*crc << 1) ^ data_word);

	if (result & 0x1000000)
		result ^= crcpoly;

	*crc = result;
}

static void mxt_calculate_crc(const u8 *base, u32 *crc, struct crc_control *crc_ctrl)
{
	const u8 *ptr = base + crc_ctrl->start_off;
	const u8 *last_val = base + crc_ctrl->end_off - 1;

#if defined(__16BIT__)
    if ((uintptr_t)base + crc_ctrl->end_off > 0xFFFF) {
        return; // 或触发错误处理
    }
#endif

    if (crc_ctrl->end_off < crc_ctrl->start_off)
        return;

    if (crc_ctrl->last_odd == true) {   /* last data frame is odd, this time calculate the last data */
	    mxt_calc_crc24(crc, crc_ctrl->last_data, *ptr);
		ptr += 1;
		crc_ctrl->last_odd = false;
	}

	while (ptr < last_val) {
		mxt_calc_crc24(crc, *ptr, *(ptr + 1));
		ptr += 2;
	}

	/* if len is odd, fill the last byte with 0 when it's the end of the whole data frame, 
	   otherwise store the last data */
	if (ptr == last_val) {
		if (crc_ctrl->data_end == true)
		    mxt_calc_crc24(crc, *ptr, 0);
		else {
		    crc_ctrl->last_data = *ptr;
			crc_ctrl->last_odd = true;
		}
	}
	
	/* Mask to 24-bit */
	*crc &= 0x00FFFFFF;
}

#ifdef CONFIG_MXT_IRQ
static ssint mxt_check_retrigen(struct mxt_data *data)
{
	u8 irqflags;
#ifdef OBJECT_T18
	ssint error;
	u8 val;
#endif
#ifdef CONFIG_MXT_HA_SEQNUM
    u8 buff;
#endif
	
	/* If it's low level trigger, it will not need retrigger */
	irqflags = irq_get_trigger_type(data->irq);
	if (irqflags & IRQF_TRIGGER_LOW) {
	    dev_info("Level triggered\n");
	    return 0;
	}

#ifdef OBJECT_T18
	if (data->T18_address) {
	     error = mxt_read_reg(data, data->T18_address + MXT_COMMS_CTRL, 1, &val);
		if (error)
			return error;

		if (!(val & MXT_COMMS_RETRIGEN)) {/* wrong in the standard driver ????? */
		    dev_info("RETRIGEN enabled\n");
			return 0;
		}
	}
#endif

#ifdef CONFIG_MXT_HA_SEQNUM
    if (data->crc_enabled) {   // need to enable retrigger in CONFIG_MXT_HA_SEQNUM mode
        buff = val | MXT_COMMS_RETRIGEN;
	    error = mxt_write_reg(data,  data->T18_address + MXT_COMMS_CTRL, 1, &buff);
        if (error)
            return error;
		
		dev_warn("Enabling RETRIGEN workaround\n");
	}
#endif

    data->use_retrigen_workaround = true;

    return 0;
}
#endif

#ifdef CONFIG_OBJECT_T7
static ssint mxt_set_t7_power_cfg(struct mxt_data *data, u8 sleep)
{
	ssint error;
	struct t7_config *new_config;
	struct t7_config deepsleep = { .active = 0, .idle = 0 };

	if (sleep == MXT_POWER_CFG_DEEPSLEEP)
	    new_config = &deepsleep;
	else
	    new_config = &data->t7_cfg; 

    error = mxt_write_reg(data,  data->T7_address, sizeof(data->t7_cfg), new_config);

	if (error)
	    return error;

	dev_dbg("Set T7 ACTV:%d IDLE:%d\n", new_config->active, new_config->idle);

	return 0;
}

static ssint mxt_init_t7_power_cfg(struct mxt_data *data)
{
	ssint error;
	bool retry = false;

recheck:
	error = mxt_read_reg(data, data->T7_address, sizeof(data->t7_cfg), &data->t7_cfg);
	if (error)
		return error;

	if (data->t7_cfg.active == 0 || data->t7_cfg.idle == 0) {
		if (!retry) {
			dev_dbg("T7 cfg zero, retry\n");
			retry = true;
			goto recheck;
		} else {
			dev_dbg("T7 cfg zero after reset, overriding\n");
			data->t7_cfg.active = 20;
			data->t7_cfg.idle = 100;
			return mxt_set_t7_power_cfg(data, MXT_POWER_CFG_RUN);
		}
	}

	dev_dbg("Initialized power cfg: ACTV %d, IDLE %d\n",
		data->t7_cfg.active, data->t7_cfg.idle);
	return 0;
}
#endif

static ssint mxt_wait_por(struct mxt_data *data) 
{
	ssint count;

	// Wait for POR completed, initialized reset time
#ifdef CONFIG_MXT_POR_POLLING
	// Wating for CHG to low
	for (count = MXT_RESET_INVALID_CHG / MXT_RESET_CHG_CHECK_TIME; count > 0 ; count--) {
		// Check the CHG pin if it's low level, that means RESET completed
		if (0 == mxt_wait_for_chg_active(MXT_RESET_CHG_CHECK_TIME)) {
			break;
		}
	}

	dev_dbg("POR Reset waiting for CHG left (%d x %d ms)", count, MXT_RESET_CHG_CHECK_TIME);

	if (!count) {
		dev_err("POR waiting failed\n");
		return -EPERM;
	}
#else
	msleep(MXT_RESET_TIME);
#endif

	return 0;
}

#if defined(CONFIG_MXT_CFG_UPGRADE) || defined(CONFIG_MXT_BOOT_FW_UPGRADE) 
static ssint mxt_t6_command(struct mxt_data *data, u16 cmd_offset, u8 value, bool wait)
{
	u16 reg;
	u8 command_register;
	u8 timeout_counter = 0;
	ssint ret;

	reg = data->T6_address + cmd_offset;
	
	ret = mxt_write_reg(data,  reg, 1, &value);
	if (ret)
		return ret;

	if (!wait)
		return 0;

    /* For the command, if it executed successfully, the command value will be zero*/
	do {
		msleep(20);

        ret = mxt_read_reg(data, reg, 1, &command_register);
		if (ret)
			return ret;
	} while (command_register != 0 && timeout_counter++ <= 100);

	if (timeout_counter > 100) {
		dev_err("T6 Command off %d val %d timeout!\n", cmd_offset, value);
		return -EIO;
	}

	dev_dbg("T6 Command off %d val %d wait %d\n", cmd_offset, value, timeout_counter);

	return 0;
}

// BIT(0) is resersed for the compatibility with maxtouch studio of /sys/
#define F_R_RSV BIT(0)
#define F_R_SOFT BIT(1)
#define F_R_HARD BIT(2)
#define F_R_WAIT BIT(3)
#define F_R_CHECK BIT(4)
#define F_RST_SOFT	(F_R_SOFT | F_R_WAIT)
#define F_RST_HARD  (F_R_HARD | F_R_WAIT)
#define F_RST_ANY	(F_R_SOFT | F_R_HARD | F_R_WAIT)

static ssint __soft_reset(struct mxt_data *data, u8 flag) 
{
	ssint ret;

	dev_dbg("Resetting chip(S)\n");

	ret = mxt_t6_command(data, MXT_COMMAND_RESET, MXT_RESET_VALUE, false);
	if (ret) {
		return ret;
	} else {
#ifdef CONFIG_MXT_HA_SEQNUM		
		/* After reset, need to update seq num to ZERO */
		// FIXME: there may be the thread sychronization issue for Seq num, unless it's called under irq disabled wrapped
		mxt_update_seq_num_lock(data, true, 0x00);
#endif
	}

	return 0;
}

static ssint __hard_reset(struct mxt_data *data, u8 flag) 
{

	dev_dbg("Resetting chip(H)\n");

	client_reset_set(true);
	
	msleep(MXT_RESET_GPIO_TIME);

#ifdef CONFIG_MXT_HA_SEQNUM
	/* After reset, need to update seq num to ZERO */
	mxt_update_seq_num_lock(data, true, 0x00);
#endif

	client_reset_set(false);

	return 0;
}

static ssint __mxt_reset(struct mxt_data *data, u8 flag) 
{
	ssint ret = -EPERM;


	dev_dbg("Mxt Reset (Flag: %02X)\n", flag);

	/* Note this function usually should be called with irq disabled unless you don't think about the Seq num 
		and If the flag is not set whether a soft or a hard mode, it's meaningless
	*/

	if (flag & F_R_SOFT) {
		ret = __soft_reset(data, flag);
		if (!ret) {
			return 0;
		}
	}
	
	if (flag & F_R_HARD) {
		ret = __hard_reset(data, flag);
		if (!ret) {
			return 0;
		}
	}

	// Wait for Reset completed by timeout
	if (flag & F_R_WAIT) {
#ifdef CONFIG_MXT_POR_STATIC_WAINTING
		msleep(MXT_RESET_INVALID_CHG);
#else
		// For initialized reset time
		msleep(MXT_RESET_TIME);

		// Wating for CHG to low
		ret = mxt_wait_por(data);
#endif
	}

	if (ret) {
		dev_err("Resetting failed(%d)\n", ret);
	}

	return ret;
}
#endif

#ifdef CONFIG_MXT_CFG_UPGRADE
static void mxt_update_crc(struct mxt_data *data, u8 cmd, u8 value)
{
	/*
	 * On failure, CRC is set to 0 and config will always be
	 * downloaded.
	 */
	data->config_crc.value = 0;
	INIT_COMPLETION(data->crc_completion);

	mxt_t6_command(data, cmd, value, true);
	/*
	 * Wait for crc message. On failure, CRC is set to 0 and config will
	 * always be downloaded.
	 */
	mxt_wait_for_completion(&data->crc_completion, MXT_CRC_TIMEOUT);
}

/*
 * mxt_update_cfg - download configuration to chip
 *
 * Atmel array Config File Format
 *
 * The rest of the file consists of one line per object instance:
 *   <TYPE> <INSTANCE> <SIZE> <CONTENTS>
 *
 *   <TYPE> - 1-byte object type as hex
 *   <INSTANCE> - 1-byte object instance number as hex
 *   <SIZE> - 1-byte object size as hex
 *   <CONTENTS> - array of <SIZE> 1-byte hex values
 */
static ssint mxt_update_cfg(struct mxt_data *data)
{
	u16 i, addr = 0;
	const u8 *cfg = data->cfg_data;
	u8 size = 0;
	u32 calculated_crc = 0;
	u8 type;
	ssint error;
	u16 writing_len;
	u16 writed_len;
	struct crc_control crc_ctrl;
	u8 *buffer;
	u32 file_cfg_crc = get_file_cfg_crc();
	const u8 *file_device_info = get_file_device_info();

	dev_info("Config updated start, size %d\n", data->cfg_length);

	/* Check ID information */ 
	buffer = (u8 *)(&data->info);
	for ( i = 0; i < MXT_OBJECT_START; i++) {
		// the maxtouch information mismatch, return error type 5
		if (buffer[i] != file_device_info[i]) {
		
		    error = -5;
		    dev_err("maxtouch information mismatch, ret=%d\n", error);
		    return error;
		}
	}
	
	/* Report All to get current config CRC */
	mxt_update_crc(data, MXT_COMMAND_REPORTALL, 1);

	mxt_process_messages_until_invalid(data);

     /* if config version and checksum match, skip upgrade, return*/
    if (data->config_crc.value == file_cfg_crc) {
		dev_info("Config CRC consistent, no need to upgrade\n");
        return 0;
	}
	
	crc_ctrl.end_off = 0;        /* initialize as 0 to sign the start of crc calculation */
    crc_ctrl.last_odd = false;
    crc_ctrl.data_end = false;
	
	/* Stop T70 Dynamic Configuration before calculation of CRC */
	mxt_update_crc(data, MXT_COMMAND_BACKUPNV, MXT_BACKUP_W_STOP);

    /* write config to ram and calculate the checksum */
    for ( i = 0; i < data->cfg_length; ) {
		
		if (cfg[i] == 117) {             /* T117 may be the first object */
			addr = data->T117_address;
		} else if (cfg[i] == 68) {       /* T68 may be the first object */
			addr = data->T68_address;
		} else if (cfg[i] == 38) {       /* T38 may be the first object */
		    addr = data->T38_address;
	    }    /* other objects' address is following T38's address in sequence */
			
		type = cfg[i++];
		i++;   /* skip the instance byte */	
		
		size = cfg[i++];

		writed_len = 0;
        do {// if more than MXT_MAX_BLOCK_WRITE bytes, write MXT_MAX_BLOCK_WRITE bytes one time
			if ((size - writed_len) >= MXT_MAX_BLOCK_WRITE)
			    writing_len = MXT_MAX_BLOCK_WRITE;
			else
			    writing_len = size - writed_len;
				
			error = mxt_write_reg(data,  addr + writed_len, writing_len, &cfg[i + writed_len]);

			if (error) {
				dev_err("Config write error, ret=%d\n", error);
				return error;
			}
			
			if ((size - writed_len) <= MXT_MAX_BLOCK_WRITE)
			    break;
			else 
				writed_len += MXT_MAX_BLOCK_WRITE;
				
		} while (1);
		
		/* Calculate crc of the config in the array, it should be started from T14 or T71 or T7 */
		if (type == 14 || type == 71 || type == 7 || crc_ctrl.end_off != 0) {

			crc_ctrl.start_off = 0;
			crc_ctrl.end_off = size;
			
		    if ((i + size) >= data->cfg_length)
		        crc_ctrl.data_end = true;
			else
			    crc_ctrl.data_end = false;
				
			mxt_calculate_crc(&cfg[i], &calculated_crc, &crc_ctrl);
		}
		
		i += size;
		addr += size;
	}
	
	if (file_cfg_crc != calculated_crc)
	    dev_warn("Config CRC in file inconsistent, calculated=%06X, file=%06X\n", 
		calculated_crc, file_cfg_crc);

    msleep(50);	//Allow delay before issuing backup and reset

	mxt_update_crc(data, MXT_COMMAND_BACKUPNV, MXT_BACKUP_VALUE);
    msleep(200);	//Allow 200ms before issuing reset
	
    error = __mxt_reset(data, F_RST_ANY);
	if (error) {
		dev_err("Reset failed, ret=%d\n", error);
		return error;
	}

	if (data->config_crc.value == file_cfg_crc) {
		dev_info("Config successfully updated\n");
	} else {
		dev_err("Config updated failed file crc %lX, config crc %lX\n", file_cfg_crc, data->config_crc);
	}

#ifdef CONFIG_OBJECT_T7
	/* T7 config may have changed */
	mxt_init_t7_power_cfg(data);
#endif
#ifdef CONFIG_MXT_IRQ
	error = mxt_check_retrigen(data);
	if (error) {
		dev_err("Check Retrigen failed, ret=%d\n", error);
		return error;
	}
#endif
	return error;
}
#endif

#ifdef CONFIG_MXT_IRQ
static ssint mxt_acquire_irq(struct mxt_data *data)
{
	ssint error;
	
	if (!data->irq) {
		register_mxt_irq(&data->irq, mxt_interrupt);
	} 
	
	//enable_irq(data->irq);
	
	if (data->use_retrigen_workaround) {
		error = mxt_process_messages_until_invalid(data);
		if (error)
		return error;
	}

	return 0;
}

static void mxt_disable_irq(struct mxt_data *data)
{
	if (data->irq) {
		disable_irq(data->irq);
	}
}

static void mxt_free_irq(struct mxt_data *data)
{
	if (data->irq) {
		register_mxt_irq(&data->irq, NULL);
		data->irq = 0;
	}
}

static ssint mxt_reset(struct mxt_data *data, u8 flag) 
{
	ssint ret = 0;

	dev_info("Resetting device(%02X)\n", flag);

	mxt_disable_irq(data);

	INIT_COMPLETION(data->reset_completion);

	ret =__mxt_reset(data, flag);

	mxt_acquire_irq(data);

	if (!ret) {
		ret = mxt_wait_for_completion(&data->reset_completion,
				      MXT_RESET_TIMEOUT);
		if (ret) {
			dev_err("Wait for Resetting timeout(%d)\n", ret);
			return ret;
		}
	} else {
		dev_err("Resetting device failed(%d)\n", ret);
			return ret;
	}

	return 0;
}
#endif

static ssint mxt_parse_object_table(struct mxt_data *data, struct mxt_object *object, u8 *ptr_id)
{
	u8 reportid = *ptr_id;
	u8 min_id, max_id;
	u8 num_instances;

    num_instances = mxt_obj_instances(object);

	if (object->num_report_ids) {
		min_id = reportid;
		reportid += object->num_report_ids * num_instances;
		max_id = reportid - 1;
	} else {
		min_id = 0;
		max_id = 0;
	}

	dev_dbg(
		"T%u Start:%u Size:%u Instances:%u Report IDs:%u-%u\n",
		object->type, object->start_address,
		mxt_obj_size(object), num_instances,
		min_id, max_id);

	switch (object->type) {
	case MXT_GEN_MESSAGE_T5:
		if (data->info.family_id == 0x80 &&
			data->info.version < 0x20) {
			/*
				* On mXT224 firmware versions prior to V2.0
				* read and discard unused CRC byte otherwise
				* DMA reads are misaligned.
				*/
			data->T5_msg_size = mxt_obj_size(object);
		} else {	
#ifdef CONFIG_MXT_HA_SEQNUM
            if (data->crc_enabled)
                data->T5_msg_size = mxt_obj_size(object);
            else
#endif
                /* CRC not enabled, so skip last byte */
			    data->T5_msg_size = mxt_obj_size(object) - 1;
		}
		data->T5_address = object->start_address;
		break;
#ifdef CONFIG_OBJECT_T6
	case MXT_GEN_COMMAND_T6:
		data->T6_reportid = min_id;
		data->T6_address = object->start_address;
		break;
#endif
#ifdef CONFIG_OBJECT_T7
	case MXT_GEN_POWER_T7:
		data->T7_address = object->start_address;
		break;
#endif
#ifdef CONFIG_OBJECT_T15
	case MXT_TOUCH_KEYARRAY_T15:
	    data->T15_address = object->start_address;
		data->T15_reportid_min = min_id;
		data->T15_reportid_max = max_id;
		data->T15_size = object->size_minus_one + 1;
		break;
#endif
#ifdef OBJECT_T18
	case MXT_SPT_COMMSCONFIG_T18:
		data->T18_address = object->start_address;
		break;
#endif
#ifdef OBJECT_T19
	case MXT_SPT_GPIOPWM_T19:
		data->T19_reportid = min_id;
		break;
#endif
#ifdef CONFIG_MXT_TOUCH_OBJECT
    case MXT_TOUCH_MULTI_T9:
	case MXT_TOUCH_MULTITOUCHSCREEN_T100:
    /* Only handle messages from first T9 instance */
		data->tch_obj_info.obj_id = object->type;
	    data->tch_obj_info.address = object->start_address;
        data->tch_obj_info.reportid_min = min_id;
        data->tch_obj_info.reportid_max = min_id + object->num_report_ids - 1;
		if (object->type == MXT_TOUCH_MULTI_T9) {
#ifdef CONFIG_OBJECT_T9
        	data->num_touchids = object->num_report_ids;
#endif
		} else /* if (object->type == MXT_TOUCH_MULTI_T100)*/ {
#ifdef CONFIG_OBJECT_T100
			/* first two report IDs reserved */
			data->num_touchids = object->num_report_ids - MXT_RSVD_RPTIDS;
#ifdef CONFIG_MXT_SECOND_TOUCH
    		data->T100_size = object->size_minus_one + 1;
        	data->T100_instances = num_instances;
#endif
#endif
		}
    	break;
#endif

#ifdef CONFIG_MXT_CFG_UPGRADE
	case MXT_SPT_USERDATA_T38:
		data->T38_address = object->start_address;
		break;
	case MXT_SPT_SERIALDATACOMMAND_T68:
		data->T68_address = object->start_address;
		break;
	case MXT_SPT_DATACONTAINER_T117:
		data->T117_address = object->start_address;
		break;
#endif
		
#ifdef CONFIG_MXT_MSG_COUNT
	case MXT_SPT_MESSAGECOUNT_T44:
	case MXT_SPT_MESSAGECOUNT_T144:
		data->msg_cnt_info.obj_id = object->type;
	    data->msg_cnt_info.address = object->start_address;
		data->msg_cnt_info.msg_count_size = mxt_obj_size(object);
	    break;
#endif

#ifdef CONFIG_MXT_SELFTEST
    case MXT_SPT_SELFTESTCONTROL_T10:
	case MXT_SPT_SELFTEST_T25:
		data->test_obj_info.obj_id = object->type;
        data->test_obj_info.address = object->start_address;
        data->test_obj_info.reportid_min = min_id;
	    break;
#endif
	}

	/* Store maximum reportid */
	data->max_reportid = reportid;
	*ptr_id = reportid;

	return 0;
}

#ifdef CONFIG_MXT_HA_SEQNUM
static bool mxt_lookup_ha_chips(const struct mxt_info *info)
{
	bool is_ha = false;
	
	if (!info) {
		return false;
	}
	
	switch (info->family_id) {
		case 0xA6:
		if (info->variant_id == 0x14) {
			// "336UD-HA"
			is_ha = true;
		}
		break;
		default:
		;
	}
	
	return is_ha;
}

static ssint mxt_resync_comm(struct mxt_data *data)
{
	ssint error;
	u8 i, num_objects;
	u32 calculated_crc = 0;
	u16 count = 0;
	bool insync = false;
	bool is_ha = false;
	u16 addr;
	u16 round;
	struct crc_control crc_ctrl;
	
    /* Start check the Seq Num */
    for ( round = 0; round < 3 && insync != true; round ++ ){
	    // 'I' Round, use overflow search or hardware reset
	    if (round == 0) {
		    // <Round.0>: Assumed Seqnum change to `0` with unknown reason, so current is 2
		    count = 1;  // one time's trying is enough	      
		    mxt_update_seq_num_lock(data, true, 2); // CRC missed + ID info, so the Info block will be 3
			
			dev_info("Resync Round <I.0>: Assumed the seq round to 2\n");
		}else if (round == 1) {
		    // <Round.1>: use the overlfow method to retrieve the seq num
		    count = 256;
		    // start with 0
		    mxt_update_seq_num_lock(data, true, 0);
			dev_info("Resync Round <I.1>: Using overflow to search seq\n");
		} else {
		    // <Round.2>: use Hardware reset to retrieve the seq number, set seq to 0
		    count = 1;
		    dev_info("Resync Round <I.2>: Using Hardware reset to sync\n");

		    __mxt_reset(data, F_RST_HARD);    // if hardware reset is not available, Round 2 can be omitted
	    }
		
		do {
			//dev_info("retry times (%d)\n", count);
			if (round == 1) {
				mxt_update_seq_num_lock(data, true, 0);
			}
			
			/* Re-read first 7 bytes of ID header */
			error = mxt_read_reg(data, 0x00, sizeof(struct mxt_info), data->msg_buf);

			if (error) {
				dev_err(
				"Resync Read Info Block failed (I2C communication error?), Seqnum(%d)", data->msg_num.txseq_num);
				return error;
			}
			
			data->info = *(struct mxt_info *)data->msg_buf;
				
			if (mxt_lookup_ha_chips(&data->info)) {
				if (is_ha == false) {
				    is_ha = true;
				    dev_info("Resync: Found HA chips\n");
				}
			} else {       // id info mismatch, only id info only firstly
				count--;
				continue;
			}
			
			num_objects = data->info.object_num;

            calculated_crc = 0;
			crc_ctrl.start_off = 0;
			crc_ctrl.end_off = sizeof(struct mxt_info);
			crc_ctrl.last_odd = false;
			crc_ctrl.data_end = false;
			/* start to calculate the information block checksum */
			mxt_calculate_crc((u8 *)&data->info, &calculated_crc, &crc_ctrl);
				
			crc_ctrl.end_off = MXT_OBJECT_SIZE;
	
			addr = MXT_OBJECT_START;
				
			for (i = 0; i < num_objects; i++) {
				/* read data to buffer, start from index 1 for crc calculating */
				error = mxt_read_reg(data, addr, MXT_OBJECT_SIZE, data->msg_buf);

				if (error) {
					dev_err(
					"Resync Read Info Block failed (I2C communication error?), Seqnum(%d)", data->msg_num.txseq_num);
					return error;
				}
				addr += MXT_OBJECT_SIZE;
					
				// the last frame data need to deal with the last data
				if (i == num_objects - 1)
				    crc_ctrl.data_end = true;
					
				mxt_calculate_crc(data->msg_buf, &calculated_crc, &crc_ctrl);
			}
			
			/* read the information block checksum */
			error = mxt_read_reg(data, addr, MXT_INFO_CHECKSUM_SIZE, data->msg_buf);
			if (error) {
				dev_err(
				"Resync Read Info Block failed (I2C communication error?), Seqnum(%d)", data->msg_num.txseq_num);
				return error;
			}
			
			/* Extract & calculate checksum */
			data->info_crc.val[0] = data->msg_buf[0];
			data->info_crc.val[1] = data->msg_buf[1];
			data->info_crc.val[2] = data->msg_buf[2];

			if (data->info_crc.value == calculated_crc) {
				dev_info(
				"Resync is complete: Info Block CRC = %06X\n", data->info_crc.value);
				insync = true;
			}

		    count--;
		} while (insync == false && count != 0);
	}

	if (insync != true) {
		error = true;
		dev_info("Resync failed\n");
		return error;
	}

	return 0;
}
#endif

static ssint mxt_read_info_block(struct mxt_data *data)
{
	ssint error;
	size_t size;
	u8 *id_buf, *buf;
	u8 i, j, num_obj_read, num_objects;
	u32 calculated_crc = 0;
	u16 addr = 0;
	u8 reportid;
	struct crc_control crc_ctrl;

	/* Read 7-byte ID information block starting at address 0 */
	size = sizeof(struct mxt_info);
	id_buf = (u8 *)(&data->info);     

	/* clear table data */
	memset(id_buf, 0, size);

    error = mxt_read_reg(data, 0, size, id_buf);
	if (error) {
		return error;
	}

	dev_info(
		 "Family: %u Variant: %u Firmware V%u.%u.%02X Objects: %u\n",
		 data->info.family_id, data->info.variant_id,
		 data->info.version >> 4, data->info.version & 0xf,
		 data->info.build, data->info.object_num);
    
#ifdef CONFIG_MXT_HA_SEQNUM
    if (mxt_lookup_ha_chips(&data->info)) {
	    dev_info("Found mXT366UD-HA\n");
    } else {
		data->crc_enabled = false;   // need to set false as it's true as first to do crc read
	}
#endif
	
	crc_ctrl.start_off = 0;
	crc_ctrl.end_off = size;
	crc_ctrl.last_odd = false;
	crc_ctrl.data_end = false;
	/* start to calculate the information block checksum */
	mxt_calculate_crc(id_buf, &calculated_crc, &crc_ctrl);
	
	/* get the objects number for rest of info block */
	num_objects = ((struct mxt_info *)id_buf)->object_num;
	
	addr = MXT_OBJECT_START;
	buf = data->msg_buf;       /* use message buf to store the info block data temporary */

	/* Valid Report IDs start counting from 1 */
	reportid = 1;

	/*
		The loop will cost dozen of milliseconds to finish whole object table, typically ~15ms
		the Lager MAX_TABLE_COUNT_ONE_CYCLE will get more effient playload of I2C, but with more memory cost
	*/
	for ( i = 0; i < num_objects; i += num_obj_read ) {
		/* read data to buffer, start from index 1 for crc calculating */
		num_obj_read = num_objects - i;
		if (num_obj_read > MAX_TABLE_COUNT_ONE_CYCLE) {
			num_obj_read = MAX_TABLE_COUNT_ONE_CYCLE;
		} else {
			// the last frame data need to deal with the last data
			crc_ctrl.data_end = true;
		}

		size = num_obj_read * sizeof(struct mxt_object);
        error = mxt_read_reg(data, addr, size, buf);
		if (error) {
			return error;
		}
		addr += size;

        /* Parse object table information */
		for (j = 0; j < num_obj_read; j++) {
			error = mxt_parse_object_table(data, (struct mxt_object *)buf + j, &reportid);
			if (error) {
				dev_err("Error %d parsing object table\n", error);
				return error;
			}
		}

		crc_ctrl.end_off = size;
		mxt_calculate_crc(buf, &calculated_crc, &crc_ctrl);
	}
	
	/* read the information block checksum */
    error = mxt_read_reg(data, addr, MXT_INFO_CHECKSUM_SIZE, buf);
	if (error) {
		return error;
	}

	/* Extract & calculate checksum */
	data->info_crc.val[0] = buf[0];
	data->info_crc.val[1] = buf[1];
	data->info_crc.val[2] = buf[2];

	/*
	 * CRC mismatch can be caused by data corruption due to I2C comms
	 * issue or else device is not using Object Based Protocol (eg i2c-hid)
	 */
	if ((data->info_crc.value == 0) || (data->info_crc.value != calculated_crc)) {
		dev_err(
			"Info Block CRC error calculated=%06X read=%06X\n",
			calculated_crc, data->info_crc.value);
		error = -EIO;
		return error;
	}

	/* Check thether T5 message is enough */
	if (data->T5_msg_size > MAX_EACH_MSG_SIZE) {
		dev_err("T5 message size %d overrun\n", data->T5_msg_size);
			return -EINVAL;		
	}

#ifdef CONFIG_MXT_MSG_COUNT
	/* If T44/ T144 exists, T5 position has to be directly after */
	if (data->msg_cnt_info.address) {
		if (data->T5_address != (data->msg_cnt_info.address + data->msg_cnt_info.msg_count_size)) {
			dev_err("Invalid T44/144 position: T5 0x%04x, T44 0x%04x size %d\n", data->T5_address, 
				data->msg_cnt_info.address, data->msg_cnt_info.msg_count_size);
			return -EINVAL;
	   }
	}
#endif

	return 0;
}

#ifdef CONFIG_MXT_TOUCH_OBJECT
#ifdef CONFIG_OBJECT_T9
static ssint mxt_read_t9_resolution(struct mxt_data *data)
{
	ssint error;
	struct t9_range range;
	unsigned char orient;
	
	error = mxt_read_reg(data, data->tch_obj_info.address + MXT_T9_RANGE, sizeof(range), &range);
	if (error)
	    return error;

	error = mxt_read_reg(data, data->tch_obj_info.address + + MXT_T9_ORIENT, 1, &orient);
	if (error)
	    return error;

	/* Handle default values */
	if (range.x == 0)
	    range.x = 1023;

	if (range.y == 0)
	    range.y = 1023;

	if (orient & MXT_T9_ORIENT_SWITCH) {
		data->max_x = range.y;
		data->max_y = range.x;
		} else {
		data->max_x = range.x;
		data->max_y = range.y;
	}

	dev_dbg("Touchscreen size X%u Y%u\n", data->max_x, data->max_y);

	return 0;
}
#endif
#ifdef CONFIG_OBJECT_T100
static ssint mxt_read_t100_config(struct mxt_data *data, bool primary)
{
	ssint error;
	u16 range_x, range_y;
	u8 cfg;
	u16 obj_size = 0;
	
#ifdef CONFIG_MXT_SECOND_TOUCH
    u8 T100_enable;
	
    if (!primary) {
	    T100_enable = data->tch_obj_info.address.T100 + data->T100_size + MXT_T100_CTRL;
	    
	    if ((T100_enable & MXT_T100_ENABLE_BIT_MASK) == 0x01 ){
		    obj_size = data->T100_size;
		} else {
		    dev_info("T100 secondary input device not enabled\n");
		    
		    return 1;
	    }
    }
#endif

    error = mxt_read_reg(data, data->tch_obj_info.address + obj_size + MXT_T100_XRANGE,
                         sizeof(range_x), &range_x);
    if (error)
        return error;

    error = mxt_read_reg(data, data->tch_obj_info.address + obj_size + MXT_T100_YRANGE,
                         sizeof(range_y), &range_y);
    if (error)
        return error;

    error =  mxt_read_reg(data, data->tch_obj_info.address + obj_size + MXT_T100_CFG1,
                          1, &cfg);
	if (error)
	    return error;

	/* Handle default values */
	if (range_x == 0)
		range_x = 1023;

	if (range_y == 0)
		range_y = 1023;

	if (cfg & MXT_T100_CFG_SWITCHXY) {
		data->max_x = range_y;
		data->max_y = range_x;
	} else {
		data->max_x = range_x;
		data->max_y = range_y;
	}

	return 0;
}
#endif
#endif

#ifdef CONFIG_MXT_KEY_OBJECT
static ssint mxt_read_t15_num_keys(struct mxt_data *data)
{
	u8 xsize, ysize;
	u16 num_keys = 0, offset = 0, instance;
	u8 T15_enable;
	ssint error = 0;
	
	// maximum instance number is 2
	for (instance = 0; instance < MXT_T15_MAX_INS; instance++) {
		offset = data->T15_size * instance;
		error = mxt_read_reg(data, data->T15_address + offset + MXT_T15_CTRL,
		                     sizeof(T15_enable), &T15_enable);
		if (error) {
			dev_err("read T15 instance(%d) CTRL failed\n", instance);
			return error;
		}

		if ((T15_enable & MXT_T15_ENABLE_BIT_MASK) != 0x01 ){
			dev_info("T15 instance(%d) input device not enabled\n", instance);
		} else {
			/* read first T15 size */
			error = mxt_read_reg(data, data->T15_address + offset + MXT_T15_XSIZE,
			                     sizeof(xsize), &xsize);
			if (error) {
				dev_err("read T15 instance(%d) XSIZE failed\n", instance);
				return error;
			}

			error = mxt_read_reg(data, data->T15_address +  offset + MXT_T15_YSIZE,
			                     sizeof(ysize), &ysize);
			if (error) {
				dev_err("read T15 instance(%d) YSIZE failed\n", instance);
				return error;
			}

			num_keys = (xsize ? xsize: 1) * ysize;
			if (instance == 0) {
				data->t15_num_keys_inst0 = num_keys;
			}
			
			data->t15_num_keys_all += num_keys;
			
			dev_info("T15 instance(%d) has %d keys (%dx%d)\n", instance, num_keys, xsize, ysize);
		}
	}
	
	return error;
}
#endif 

#ifdef CONFIG_MXT_TOUCH_OBJECT
static ssint mxt_initialize_input_device(struct mxt_data *data, bool primary)
{
	ssint error = -ENODEV;

	if (data->tch_obj_info.obj_id == MXT_TOUCH_MULTI_T9) {
#ifdef CONFIG_OBJECT_T9
		error = mxt_read_t9_resolution(data);
#endif
	} else if (data->tch_obj_info.obj_id == MXT_TOUCH_MULTITOUCHSCREEN_T100) {
#ifdef CONFIG_OBJECT_T100
		error = mxt_read_t100_config(data, primary);
#endif
	}

	if (error) {
		dev_warn("Failed to read input x/y config\n");
	} else {
		dev_info("T%d Touchscreen size X%u Y%u\n", data->tch_obj_info.obj_id, data->max_x, data->max_y);
	}

	return error;
}
#endif

static ssint mxt_configure_objects(struct mxt_data *data)
{
	ssint error = 0;

#ifdef CONFIG_OBJECT_T7
	error = mxt_init_t7_power_cfg(data);
	if (error) {
		dev_err("Failed to initialize power cfg\n");
		return error;
	}
#endif

#ifdef CONFIG_MXT_CFG_UPGRADE
	if (data->cfg_length) {
		error = mxt_update_cfg(data);
		if (error)
		    dev_warn("Error %d updating config\n", error);
	}
#endif
#ifdef CONFIG_MXT_IRQ
	error = mxt_check_retrigen(data);
	if (error)
	    dev_err("RETRIGEN Not Enabled or unavailable\n");
#endif
#ifdef CONFIG_MXT_TOUCH_OBJECT
	if (data->tch_obj_info.reportid_min) {
		error = mxt_initialize_input_device(data, true);
		if (error) {
			dev_warn("Error %d registering first touch device\n", error);
			return error;
		}

	#ifdef CONFIG_MXT_SECOND_TOUCH	
		if (data->T100_instances > 1) {
			error = mxt_initialize_input_device(data, false);
			if (error)
				dev_warn("Error %d registering secondary touch device\n", error);
			} else {
			dev_warn("No touch object detected\n");
		}
	#endif
	}
#endif

#ifdef CONFIG_MXT_KEY_OBJECT
	if (data->T15_reportid_min) {
		error = mxt_read_t15_num_keys(data);
		if (error) {
			// Set key to zero.
			data->t15_num_keys_inst0 = 0;
			dev_warn("Failed get t15 instance(0) numkeys, set to 0\n");
		}
	}
#endif

	return error;
}

ssint mxt_initialize(void/*client_controller_t*/ *client)
{
	struct mxt_data *data = &g_mxt_data;

	ssint error;
#ifdef CONFIG_MXT_BOOT
    s8 recovery_attempts = 0;
#endif
#ifdef CONFIG_MXT_SELFTEST
	u8 cmd;
#endif

	dev_info("<MXT> MICROCHIP MaXTouch MCU Driver V%s\r", DRIVER_VERSION_NUMBER);
	
    /*************************************************************************************
	 ***********************************Modify Note***************************************
	 1. I2C need to be initialized, 
	 2. RST pin initialized to be output high level,
	 3. CHG pin initialized to be input, 
	 4. External interrupt initialized to be low level trigger in priority, 
	    or falling edge trigger 
	 
	 All of these are done in this example by atmel_start_init() 
	 *************************************************************************************/
	
	INIT_COMPLETION(data->chg_completion);
	INIT_COMPLETION(data->reset_completion);
	INIT_COMPLETION(data->crc_completion);

#ifndef CONFIG_MXT_IRQ
#if defined(CONFIG_MXT_CFG_UPGRADE) || defined(CONFIG_MXT_BOOT_FW_UPGRADE) 
	// Use Polling callback for competion event
	COMP_SET_POLL(data->chg_completion, (fn_compelete_poll_t)mxt_process_messages_auto, (complete_param_t)data);
	COMP_SET_POLL(data->reset_completion, (fn_compelete_poll_t)mxt_process_messages_auto, (complete_param_t)data);
	COMP_SET_POLL(data->crc_completion, (fn_compelete_poll_t)mxt_process_messages_auto, (complete_param_t)data);
#endif
#endif

#ifdef CONFIG_MXT_HA_SEQNUM
    data->msg_num.txseq_num = 0x00; //Initialize the TX seq_num
    data->crc_enabled = true;	//Initialize as true to read information block 
#endif
	
	data->client = client;

#ifdef CONFIG_MXT_CFG_UPGRADE
	data->cfg_data = get_file_cfg_data();
	data->cfg_length = get_file_cfg_length();
#endif

	// Wait for POR compeleted
	mxt_wait_por(data);

	while (1) {
		error = mxt_read_info_block(data);
		if (!error)
			break;

#ifdef CONFIG_MXT_HA_SEQNUM    
        if (data->crc_enabled) {  // resync one time to read information block again
			if (mxt_resync_comm(data)) {
				// resync failed directly exit
				dev_info("Read Info block resync failed, exit");
				return 0;
			}
			// resyc successfully, read inforamtion block again
			error = mxt_read_info_block(data);
			if (!error)
			    break;
		}
#endif

#ifdef CONFIG_MXT_BOOT
        // HA chips don't need to check bootloader??
		/* Check bootloader state */
		error = mxt_probe_bootloader(data, false);
		if (error) {
			dev_info("Trying alternate bootloader address\n");
			error = mxt_probe_bootloader(data, true);
			if (error) {
				/* Chip is not in appmode or bootloader mode */
				return error;
			}
		}

		/* OK, we are in bootloader, see if we can recover */
		if (++recovery_attempts > 1) {
			dev_err("Could not recover from bootloader mode\n");
			/*
			* We can reflash from this state, so do not
			* abort initialization.
			*/
			data->in_bootloader = true;
			return 0;
		}

		/* Attempt to exit bootloader into app mode */
		mxt_send_bootloader_cmd(data, false);
		msleep(MXT_FW_RESET_TIME);
#else
		dev_err("<MXT> Read Info Block failed %d\r", error);
		return error;
#endif
	}

#ifdef CONFIG_MXT_IRQ
	error = mxt_acquire_irq(data);
	if (error)
		return error;
#endif

	error = mxt_configure_objects(data);
	if (error)
		return error;

#ifdef CONFIG_MXT_SELFTEST
	if (data->test_obj_info.obj_id == MXT_SPT_SELFTEST_T25) {
		cmd = MXT_T25_TEST_ALL;
	} else if (data->test_obj_info.obj_id == MXT_SPT_SELFTESTCONTROL_T10) {
		cmd = MXT_T10_TEST_ALL;
	} else {
		cmd = 0;
	}

    // test all after initialization, T10/ T25 must be enabled and report enabled in the config
	if (cmd) {
		error = mxt_set_selftest(data, cmd, true);
		if (error != 0) {
			dev_err("Set Selftest to test all failed, T10/ T25 may be not enabled\n");
			return error;
		}
	}
#endif

	return 0;
}

void mxt_remove(void)
{
	struct mxt_data *data = &g_mxt_data;

	dev_info("<MXT> MICROCHIP MaXTouch removed\r");
	
#ifdef CONFIG_MXT_IRQ
	mxt_free_irq(data);
#endif

	COMPLETE(data->chg_completion);
	COMPLETE(data->reset_completion);
	COMPLETE(data->crc_completion);

	memset(data, 0, sizeof(*data));
}

void mxt_bus_listener(/*i2c_msg_t*/void *msg)
{
	struct mxt_data *data = &g_mxt_data;
	i2c_msg_t *pmsg = (i2c_msg_t*)msg;
	static u16 reg = 0;

	if (!data->T5_address)
		return;

	dev_dbg("<MXT> listen reg %04x (len %d flag %02X)\r", reg, pmsg->len, pmsg->flag);
	print_hex_dump(DEBUG_DBG, "<MXT> listen msg:", 0, data->T5_msg_size - 1, 0,
		pmsg->buf, pmsg->len, false);

	if ((pmsg->flag & I2C_M_RD)) {
		if (reg == data->T5_address && pmsg->len >= data->T5_msg_size - 1) {
			mxt_proc_message(data, pmsg->buf);
		}
	} else {
		// FIXME: will the address move forward when len more than 2 ?
		if (pmsg->len >= 2) {
			reg = *(u16 *)pmsg->buf;
		} else {
			reg = 0;
		}
	}
}

#ifdef CONFIG_MXT_BOOT_FW_UPGRADE
static ssint mxt_check_firmware_format(const struct firmware *fw)
{
	size_t pos = 0;
	char c;

	while (pos < fw->size) {
		c = *(fw->data + pos);

		if (c < '0' || (c > '9' && c < 'A') || c > 'F')
			return 0;

		pos++;
	}

	/*
	 * To convert file try:
	 * xxd -r -p mXTXXX__APP_VX-X-XX.enc > maxtouch.fw
	 * xxd -i maxtouch.fw > maxtouch.h
	 */
	dev_err("Aborting: firmware file must be in binary format\n");

	return -EINVAL;
}

static ssint mxt_load_fw(struct mxt_data *data, const firmware_t *fw)
{
	u16 frame_size;
	u32 pos = 0;
	u32 retry = 0;
	u16 frame = 0;
	ssint ret;

	/* Check for incorrect enc file */
	ret = mxt_check_firmware_format(fw);

	if (ret) {
		goto release_firmware;
	} else {
		dev_info("File format is okay\n");		
	}

	if (!data->in_bootloader) {
		/* Change to the bootloader mode */
		data->in_bootloader = true;

		ret = mxt_t6_command(data, MXT_COMMAND_RESET,
				     MXT_BOOT_VALUE, false);
		if (ret) {
			goto release_firmware;
		} else {
			dev_info("Sent bootloader command.\n");
		}

#ifdef CONFIG_MXT_HA_SEQNUM
		// Reset command will make the device seq number to ZERO
		// Note: this mostly won't be a thread sync issue because if reset finished, it enterred bootloader mode without seq num needed
		// We don't use lock around the reset command because it's in bootloader now
		mxt_update_seq_num_lock(data, true, 0x00);
#endif
		msleep(MXT_RESET_TIME);

		/* Do not need to scan since we know family ID */
		ret = mxt_lookup_bootloader_address(data, 0);
		if (ret) {
			goto release_firmware;
		} else {
			dev_info("Found bootloader I2C address\n");
		}	
	} else {
		// Already in bootloader mode
	}

	ret = mxt_check_bootloader(data, MXT_WAITING_BOOTLOAD_CMD, false);
	if (ret) {
		/* Bootloader may still be unlocked from previous attempt */
		ret = mxt_check_bootloader(data, MXT_WAITING_FRAME_DATA, false);
		if (ret)
			goto disable_irq;
	} else {
		dev_info("Unlocking bootloader\n");

		/* Unlock bootloader */
		ret = mxt_send_bootloader_cmd(data, true);
		if (ret)
			goto disable_irq;
	}

	while (pos < fw->size) {
		ret = mxt_check_bootloader(data, MXT_WAITING_FRAME_DATA, true);
		if (ret)
			goto disable_irq;

		frame_size = ((*(fw->data + pos) << 8) | *(fw->data + pos + 1));

		/* Take account of CRC bytes */
		frame_size += 2;

		if (frame_size > 0xFFFF || pos + frame_size > fw->size) {
			dev_err("frame_size %d overflow %d bytes\n", frame_size,  fw->size - (pos + frame_size));
			goto disable_irq;
		}

		/* Write one frame to device */
		ret = mxt_bootloader_write(data->client, data->bootloader_addr, &fw->data[pos], frame_size);
		if (ret)
			goto disable_irq;

		ret = mxt_check_bootloader(data, MXT_FRAME_CRC_PASS, true);
		if (ret) {
			retry++;

			/* Back off by 20ms per retry */
			msleep(retry * 20);

			if (retry > 20) {
				dev_err("Retry count exceeded\n");
				goto disable_irq;
			}
		} else {
			retry = 0;
			pos += frame_size;
			frame++;
		}

		if (pos >= fw->size) {
			dev_info("Sent %u frames, %lu bytes\n",
				frame, fw->size);
		}
		else if (frame % 50 == 0) {
			dev_info("Sent %u frames, %lu/%lu bytes\n",
				frame, pos, fw->size);
		}
	}

	dev_dbg("Sent %d frames, %d bytes\n", frame, pos);

	/*
	 * Wait for device to reset. Some bootloader versions do not assert
	 * the CHG line after bootloading has finished, so ignore potential
	 * errors.
	 * 
	 */
	msleep(MXT_FW_FLASH_TIME);

	/* Wait for chip to leave bootloader*/
	ret = mxt_wait_for_chg_active(MXT_BOOTLOADER_WAIT);
	if (ret) {
		dev_err("Wait for Firmware update timeout\n");
		goto disable_irq;
	}

disable_irq:
	// mxt_disable_irq(data);	// Move to parent's call
release_firmware:
	// release_firmware(fw);

	if (!ret) { 
		// We move here that after firmware finished, the interrupt may be working to processing message,
		// So we should keep irq disable before assert the exit of bootloader
		data->in_bootloader = false;
	}

	return ret;
}

ssint mxt_update_fw_store(const firmware_t *fw)
{
	struct mxt_data *data = &g_mxt_data;
	ssint error = 0;

	if (data->info_crc.value == fw->info_crc) {
		dev_info("Firmware info crc consistent, no need to upgrade\n");
		return 0;
	}

#ifdef CONFIG_MXT_IRQ
	// Disable IRQ
	mxt_disable_irq(data);
#endif

	// Clear config
	// mxt_clear_cfg(data);

	error = mxt_load_fw(data, fw);
	if (error) {
		dev_err("The firmware update failed(%d)\n. IRQ disabled.", error);
		
		// Not the `irq` should be disabled to call __mxt_reset() for the Seq num synchronization
		return error;
	} else {
		dev_info("The firmware update succeeded, reseting\n");
		msleep(MXT_FW_FLASH_TIME);	
	}

	__mxt_reset(data, F_RST_ANY);	// Any reset

	/* Read infoblock to determine device type */
	error = mxt_read_info_block(data);
	if (error) {
		dev_err("Re-Read Info Block failed(%d)\n", error);
		return error;
	}

#ifdef CONFIG_MXT_IRQ
	// Request IRQ
	error = mxt_acquire_irq(data);
	if (error) {
		dev_err(dev, "Re-Request IRQ failed(%d)\n", error);
		return error;
	}
#endif

	// Update config
#ifdef CONFIG_MXT_CFG_UPGRADE
	if (data->cfg_length) {
		error = mxt_update_cfg(data);
		if (error)
		    dev_warn("Error %d updating config\n", error);
			return error;
	}
#endif

	return 0;
}

#endif

void mxt_register_screen_callback(object_screen_call_event callback)
{
#ifdef CONFIG_OBJECT_SCREEN_STATUS
	g_mxt_data.screen_event = callback;
#endif
}

void mxt_register_touch_callback(object_touch_call_event callback)
{
#ifdef CONFIG_MXT_TOUCH_OBJECT
	g_mxt_data.touch_event = callback;
#endif
}

void mxt_register_button_callback(object_button_call_event callback)
{
#ifdef CONFIG_MXT_KEY_OBJECT
	g_mxt_data.button_event = callback;
#endif
}
