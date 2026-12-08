#include <pic18f6627.h>
#include "fram-read.h"

/* Archived HW211 wiring: RF7=/CS, RD4=SDO2, RD5=SDI2, RD6=SCK2.
 * PORTD is also the RTL8019 data bus. All operations are synchronous and
 * relinquish it before returning; the application runs without interrupts.
 * Only RDSR (05) and READ (03) are ever sent as instructions. */
static void release_bus(void)
{
    LATF |= 0x80u;
    SSP2CON1 = 0u;
    TRISD = 0xffu;
}
void fram_read_init(void)
{
    LATF |= 0x80u;
    TRISF &= (unsigned char)~0x80u;
    release_bus();
}
static void acquire_bus(void)
{
    /* No NIC read/write strobe may be active when driving PORTD. */
    LATE |= 0x60u;
    LATF |= 0x80u;
    SSP2CON1 = 0u;
    LATD &= (unsigned char)~0x50u;
    TRISD = 0xafu;
    SSP2STAT = 0x40u; /* CKE=1, CKP=0: SPI mode 0. */
    SSP2CON1 = 0x22u; /* Master FOSC/64: 625 kHz at 40 MHz. */
    LATF &= (unsigned char)~0x80u;
}
static unsigned char exchange(unsigned char out, unsigned char *in)
{
    unsigned int remaining = 10000u;
    SSP2BUF = out;
    while ((SSP2STAT & 1u) == 0u) {
        __asm
            clrwdt
        __endasm;
        if (--remaining == 0u) return 0u;
    }
    *in = SSP2BUF;
    return 1u;
}
unsigned char fram_read_status(unsigned char *status)
{
    unsigned char ignored, ok;
    acquire_bus();
    ok = exchange(0x05u, &ignored) && exchange(0u, status);
    release_bus();
    return ok;
}
unsigned char fram_read_block(unsigned int address, unsigned char *data, unsigned char length)
{
    unsigned char ignored, ok;
    if (!length || length > 32u || address > 65535u - (length - 1u)) return 0u;
    acquire_bus();
    ok = exchange(0x03u, &ignored) && exchange(address >> 8, &ignored) &&
         exchange(address, &ignored);
    while (ok && length--) ok = exchange(0u, data++);
    release_bus();
    return ok;
}
