#ifndef __UP_LOGGING_H
#define __UP_LOGGING_H

#include "types.h"

#define DEFAULT_LOG_BUFFER_SIZE 128
#define DEFAULT_ROWDATA_SIZE 16

enum {
    DEFAULT_DEBUG = 2,
    DEBUG_NONE = 255,
    DEBUG_DBG = 3,
    DEBUG_INFO = 1,
    DEBUG_INIT = 1,
    DEBUG_APP = 1,
    DEBUG_HIDIF = 3,
    DEBUG_5030 = 3,
    DEBUG_HAL = 4,
    DEBUG_HW = 4,
    DEBUG_HID = 4,
    DEBUG_DEV = 1,
    DEBUG_TSL = 5,
    DEBUG_MPTT = 1,
    DEBUG_MXT = 5,
    DEBUG_OBP = 3,
    DEBUG_CLIENT = 3,

    DEBUG_WARN = 1,
    DEBUG_ERR = 1,

    DEFAULT_ERROR = 0,
    ERROR_NONE = 255,
    ERROR_APP = 1,
    ERROR_HIDIF = 1,
    ERROR_BUS = 1,
    ERROR_5030 = 1,
    ERROR_MPTT = 1,
    ERROR_HAL = 1,
    ERROR_HW = 2,
    ERROR_HID = 1,
    ERROR_DEV = 1,

    WARN_DEV = 2,
};
typedef uint8_t verbose_t;

void set_verbose_level(verbose_t level);

#define DEFAULT_ROWDATA_SIZE 16
#define DUMP_PREFIX_NONE     0
#define DUMP_PREFIX_ADDRESS  1
#define DUMP_PREFIX_OFFSET   2
void dev_print_hex_dump(verbose_t level, const char *prefix_str, int prefix_type,
    int rowsize, int groupsize, const void *buf, size_t len,
    bool ascii, ...);
void dev_print(verbose_t level, char* format, ...);

#ifdef CONFIG_DEBUG
    #define dev_dbg(format, ...) \
        ((DEBUG_DBG <= DEFAULT_DEBUG) ? dev_print(DEBUG_DBG, format, ##__VA_ARGS__) : ((void)0))
    #define dev_info(format, ...) \
        ((DEBUG_INFO <= DEFAULT_DEBUG) ? dev_print(DEBUG_INFO, format, ##__VA_ARGS__) : ((void)0))
    #define dev_warn(format, ...) \
        ((DEBUG_WARN <= DEFAULT_DEBUG) ? dev_print(DEBUG_WARN, format, ##__VA_ARGS__) : ((void)0))
    #define dev_err(format, ...) \
        ((DEBUG_ERR <= DEFAULT_DEBUG) ? dev_print(DEBUG_ERR, format, ##__VA_ARGS__) : ((void)0))
    #define print_hex_dump(level, prefix_str, prefix_type, rowsize, groupsize, buf, len, ascii) \
        ((level <= DEFAULT_DEBUG) ? dev_print_hex_dump(level, prefix_str, prefix_type, rowsize, groupsize, buf, len, ascii) : ((void)0))

#else
    #define dev_dbg(format, ...) ((void)0)
    #define dev_info(format, ...) ((void)0)
    #define dev_warn(format, ...) ((void)0)
    #define dev_err(format, ...) ((void)0)
    #define print_hex_dump(level, prefix_str, prefix_type, rowsize, groupsize, buf, len, ascii) ((void)0)
#endif


void DBG_INFO_FUNCTION(verbose_t level, char* format, ...);
void DBG_FUNCTION(verbose_t level, char *format, const unsigned char *data, int len, const char * dformat, ...);

#ifdef CONFIG_DEBUG
    #define DBG_INFO(level, format, ...) \
        ((level <= DEFAULT_DEBUG) ? DBG_INFO_FUNCTION(level, format, ##__VA_ARGS__) : ((void)0))

    #define DBG(level, format, data, len, dformat, ...) \
        ((level <= DEFAULT_DEBUG) ? DBG_FUNCTION(level, format, data, len, dformat, ##__VA_ARGS__) : ((void)0))
#else
    #define DBG_INFO(level, format, ...)  ((void)0)
    #define DBG(level, format, data, len, dformat, ...)  ((void)0)
#endif

#endif