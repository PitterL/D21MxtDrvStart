/*
 * crc.h
 *
 * Created: 6/20/2018 6:58:25 PM
 *  Author: A41450
 */ 

void __crc24(uint32_t *crc, uint8_t firstbyte, uint8_t secondbyte);
uint8_t crc8(const void *data, uint32_t len);
uint32_t crc24(const void *data, uint32_t len);