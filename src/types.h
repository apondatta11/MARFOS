/* types.h - Basic type definitions */
#ifndef TYPES_H
#define TYPES_H

typedef unsigned int   uint32_t;
typedef unsigned short uint16_t;
typedef unsigned char  uint8_t;
typedef int            int32_t;
typedef short          int16_t;
typedef char           int8_t;

typedef uint32_t size_t;
typedef uint8_t  bool_t;

#define TRUE   1
#define FALSE  0
#define OK     1
#define SYSERR (-1)

#define NULL  ((void*)0)

#endif