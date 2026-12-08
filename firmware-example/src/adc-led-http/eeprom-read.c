#include <pic18f6627.h>
#include "eeprom-read.h"

/* Read-only random reads from the existing 24LC512 on RC3/RC4. */
static unsigned char wait_i2c(void)
{
    unsigned int remaining = 10000u;
    while ((PIR1 & 8u) == 0u) {
        __asm
            clrwdt
        __endasm;
        if (--remaining == 0u) return 0u;
    }
    return 1u;
}
static unsigned char operation(unsigned char mask)
{
    PIR1 &= (unsigned char)~8u;
    SSP1CON2 |= mask;
    return wait_i2c();
}
static unsigned char send_byte(unsigned char byte)
{
    PIR1 &= (unsigned char)~8u;
    SSP1BUF = byte;
    return wait_i2c() && (SSP1CON2 & 0x40u) == 0u;
}
void web_eeprom_init(void)
{
    TRISC |= 0x18u;
    SSP1CON1 = 0x28u;
    SSP1CON2 = 0u;
    SSP1STAT = 0x80u;
    SSP1ADD = 99u;
}
unsigned char web_eeprom_read(unsigned int address, unsigned char *data, unsigned char length)
{
    unsigned char ok;
    if (!length) return 1u;
    ok = operation(1u) && send_byte(0xa0u) && send_byte(address >> 8) &&
         send_byte(address) && operation(2u) && send_byte(0xa1u);
    while (ok && length) {
        ok = operation(8u);
        if (!ok) break;
        *data++ = SSP1BUF;
        --length;
        if (length) SSP1CON2 &= (unsigned char)~0x20u;
        else SSP1CON2 |= 0x20u;
        ok = operation(0x10u);
    }
    return operation(4u) && ok;
}
