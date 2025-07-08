#include <stdlib.h>  
#include <stdio.h>  
#include <stdarg.h>

#include "logging.h"

verbose_t g_verbose_level = DEFAULT_DEBUG;

void set_verbose_level(verbose_t level)
{
    g_verbose_level = level;
}

#ifdef CONFIG_DEBUG
void _logv(verbose_t level, const char *format, const unsigned char *data, int len, const char *dformat, int rowsize, va_list args)
{
    char buffer[DEFAULT_LOG_BUFFER_SIZE]; // Fixed size buffer, adjust size as needed

    if (level > g_verbose_level)
        return;

    if (rowsize <= 0) {
        rowsize = DEFAULT_ROWDATA_SIZE;
    }

    if (format) {
        // Use vsnprintf to format directly into the fixed buffer
        int written = vsnprintf(buffer, sizeof(buffer), format, args);

        // Check for encoding errors
        if (written < 0) {
            // Handle encoding error
            printf("Encoding error occurred in vsnprintf error %d.\r\n", written);
            return;
        }

        // Ensure the string ends with \r\n
        if (written > 0) {
            if (written >= sizeof(buffer) - 3) {
                // Buffer is not enough, handle truncation
                written = sizeof(buffer) - 4;
                // printf("Warning: Log message truncated %d chars, due to buffer size limit.\r\n", written - sizeof(buffer));
            } else {
                // Ensure the string ends with \r\n
                written--; // SKip '\0'
                if (buffer[written] == '\n' || buffer[written] == '\r') {
                    written--;
                }

                if (buffer[written] == '\n' || buffer[written] == '\r') {
                    written--;
                }
            }

            if (!len) {
                buffer[written + 1] = '\r'; // Return char
                buffer[written + 2] = '\n'; // Return char
                buffer[written + 3] = '\0'; // Ensure null-terminated string
            }
        }
        printf("%s", buffer);
    }

    if (len) {  // Zero address is Peripherial memory
        for (int i = 0; i < len; i++) {
            if (len > rowsize && !(i % rowsize)) {
                if (i) {
                    printf("\r\n");
                }
                printf("%04X: ", i);
            }
            printf(dformat ? dformat : "%02X ", data[i]);
        }
        printf("\r\n");
    }
}

void dev_print_hex_dump(verbose_t level, const char *prefix_str, int prefix_type,
                    int rowsize, int groupsize, const void *buf, size_t len,
                    bool ascii, ...)
{
    va_list args;
    va_start(args, ascii);

    _logv(level, prefix_str, buf, len, NULL, rowsize, args);

    va_end(args);
}

void dev_print(verbose_t level, char* format, ...)
{
    va_list args;
    va_start(args, format);

    _logv(level, format, NULL, 0, NULL, DEFAULT_ROWDATA_SIZE, args);
	
    va_end(args);
}

void DBG_FUNCTION(verbose_t level, char *format, const unsigned char *data, int len, const char * dformat, ...)
{
    va_list args;
    va_start(args, dformat);

    _logv(level, format, data, len, dformat, DEFAULT_ROWDATA_SIZE, args);
    va_end(args);
}

void DBG_INFO_FUNCTION(verbose_t level, char* format, ...)
{
    va_list args;
    va_start(args, format);

    _logv(level, format, NULL, 0, NULL, DEFAULT_ROWDATA_SIZE, args);
	
    va_end(args);
}
#else
void dev_print(verbose_t level, char* format, ...)
{

}

void dev_print_hex_dump(verbose_t level, const char *prefix_str, int prefix_type,
                    int rowsize, int groupsize, const void *buf, size_t len,
                    bool ascii)
{

}

#endif