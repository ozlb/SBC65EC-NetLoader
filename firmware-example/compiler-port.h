#ifndef BLOCKUTS_COMPILER_PORT_H
#define BLOCKUTS_COMPILER_PORT_H
#if defined(__XC8)
#include <xc.h>
#define FW_CLEAR_WATCHDOG() CLRWDT()
#define FW_RESET() RESET()
#else
#include <pic18f6627.h>
#define FW_CLEAR_WATCHDOG() do { __asm clrwdt __endasm; } while (0)
#define FW_RESET() do { __asm reset __endasm; } while (0)
#endif
#endif
