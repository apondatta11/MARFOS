/* serial.h - Serial port driver interface */
#ifndef SERIAL_H
#define SERIAL_H

#include "types.h"

void serial_init(void);
void serial_putc(char c);
void serial_puts(const char* str);
void serial_put_int(int32_t num);
void serial_put_uint(uint32_t num);
void serial_put_hex(uint32_t num);
char serial_getc(void);

#endif