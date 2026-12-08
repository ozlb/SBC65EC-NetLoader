#include <pic18f6627.h>
#include "bench-ethernet.h"
#include "loader.h"
#include "uip.h"
#include "uip_arp.h"
#include "adc-http.h"
#include "threshold.h"
#ifdef IMNODES_NATIVE
#include "native.h"
/* Reuse the qualified board clock/transport integration with direct C graphs. */
#define rt_clock_faults ng_clock_faults
#define rt_run ng_run
#define rt_scan ng_clock_step
#define rt_led ng_led
#define rt_init ng_init
#define rt_udp_init ng_udp_init
#define rt_udp_release ng_udp_release
#endif
#if defined(IMNODES_RUNTIME) || defined(IMNODES_NATIVE)
#define IMNODES_GRAPH_ACTIVE
#endif
#ifdef IMNODES_GRAPH_ACTIVE
#ifdef IMNODES_RUNTIME
#include "protocol.h"
#endif
static unsigned int timer_last;
static unsigned long timer_ticks;
/* Reuse Timer0: Fosc/4, prescaler 128, 12.8 us/tick at 40 MHz.
 * Its existing network rearm is explicitly accounted for below.
 * See ../../archive/2026-12-08-native-transition/docs/runtime-profile.md#memory-and-execution. */
static void runtime_poll(void)
{
    unsigned int now, delta;
    unsigned char low = TMR0L;
    now = ((unsigned int)TMR0H << 8) | low;
    if (INTCON & 4u) {
        /* More than one counter interval may have passed. Do not silently use
         * an aliased elapsed time; stop physical output and report the fault. */
        ++rt_clock_faults;
        rt_run(0);
    }
    INTCON &= (unsigned char)~4u;
    delta = now - timer_last;
    timer_last = now;
    /* Units are tenths of a microsecond, so conversion has no drift. */
    timer_ticks += (unsigned long)delta * 128ul;
    if (timer_ticks >= 100000ul) {
        delta = (unsigned int)(timer_ticks / 10000ul);
        timer_ticks %= 10000ul;
        /* Digital mapping matches the existing HTTP monitor. */
#ifdef IMNODES_RUNTIME
        {
            unsigned char i, slot = 12, ports[5];
            ports[0] = PORTA; ports[1] = PORTB; ports[2] = PORTC;
            ports[3] = PORTF; ports[4] = PORTG;
            for (i = 0; i < 6; ++i) rt_values[slot++] = (ports[0] >> i) & 1u;
            for (i = 0; i < 8; ++i) rt_values[slot++] = (ports[1] >> i) & 1u;
            for (i = 0; i < 3; ++i) rt_values[slot++] = (ports[2] >> i) & 1u;
            rt_values[slot++] = (ports[2] >> 5) & 1u;
            for (i = 0; i < 8; ++i) rt_values[slot++] = (ports[3] >> i) & 1u;
            for (i = 0; i < 4; ++i) rt_values[slot++] = (ports[4] >> i) & 1u;
        }
#else
        ng_ports(PORTA, PORTB, PORTC, PORTF, PORTG);
#endif
#ifdef IMNODES_NATIVE
        {
            unsigned int start, end;
            unsigned char lo = TMR0L;
            start = ((unsigned int)TMR0H << 8) | lo;
            rt_scan(delta);
            lo = TMR0L;
            end = ((unsigned int)TMR0H << 8) | lo;
            if (ng_running) {
                ng_last_scan_ticks = end - start;
                if (ng_last_scan_ticks > ng_max_scan_ticks) ng_max_scan_ticks = ng_last_scan_ticks;
            }
        }
#else
        rt_scan(delta);
#endif
    }
    if (rt_led) LATB |= 0x40u;
    else LATB &= (unsigned char)~0x40u;
}
#endif
#ifdef ADC_FRAM_TEST
#include "fram-read.h"
#endif

static void send_pending(void)
{
    if (uip_len) {
        uip_arp_out();
        loader_send_frame(uip_buf, uip_len);
        uip_len = 0u;
    }
}
void loader_network_frame(unsigned char length)
{
    uip_len = length;
    if (uip_buf[12] != 8u) return;
    if (uip_buf[13] == 6u && length >= 42u) {
        uip_arp_arpin();
        if (uip_len) loader_send_frame(uip_buf, uip_len);
        uip_len = 0u;
    } else if (uip_buf[13] == 0u && length >= 34u) {
        uip_arp_ipin();
        uip_input();
        send_pending();
#ifdef IMNODES_GRAPH_ACTIVE
        rt_udp_release();
#endif
    }
}
void main(void)
{
    uip_ipaddr_t address;
    struct uip_eth_addr mac = {{0, 4, 0xa3, 0, 0, 0}};
    unsigned int sample;
    unsigned char i, arp_ticks = 0u, led = 0u, channel = 0u;
    INTCON = 0u;
    LATB &= (unsigned char)~0x40u;
    TRISB &= (unsigned char)~0x40u;
    /* Match the existing dashboard's twelve analog channels; only A0 drives RB6. */
    TRISA |= 0x2fu;
    TRISF |= 0x7fu;
    ADCON0 = 1u;
    ADCON1 = 0x00u;
    ADCON2 = 0xbeu;
    uip_init();
    uip_arp_init();
    uip_ipaddr(address, 192, 168, 50, 99);
    uip_sethostaddr(address);
    uip_ipaddr(address, 255, 255, 255, 0);
    uip_setnetmask(address);
    uip_ipaddr(address, 192, 168, 50, 1);
    uip_setdraddr(address);
    uip_setethaddr(mac);
    uip_listen(HTONS(80u));
#ifdef ADC_FRAM_TEST
    fram_read_init();
#endif
    bench_ethernet_init();
    adc_http_init();
#ifdef IMNODES_GRAPH_ACTIVE
    rt_init();
    rt_udp_init();
    timer_last = 0; timer_ticks = 0;
#endif
    ADCON0 |= 2u;
    T0CON = 0x86u;
    /* In 16-bit mode, write HIGH first; writing LOW commits both bytes. */
    TMR0H = 0u;
    TMR0L = 0u;
    for (;;) {
        __asm
            clrwdt
        __endasm;
        if ((ADCON0 & 2u) == 0u) {
            sample = ((unsigned int)ADRESH << 8) | ADRESL;
#ifdef IMNODES_RUNTIME
            rt_values[channel] = sample;
#elif defined(IMNODES_NATIVE)
            ng_sample(channel, sample);
#else
            if (channel == 0u) {
                led = adc_threshold_state(sample, led);
            }
            if (led) LATB |= 0x40u;
            else LATB &= (unsigned char)~0x40u;
#endif
            adc_http_sample(channel, sample);
            if (++channel == 12u) channel = 0u;
            ADCON0 = (channel << 2) | 1u;
            ADCON0 |= 2u;
        }
        bench_ethernet_poll();
#ifdef IMNODES_GRAPH_ACTIVE
        runtime_poll();
#endif
        i = TMR0L;
        if (TMR0H & 0x80u) {
#ifdef IMNODES_GRAPH_ACTIVE
            runtime_poll();
#endif
            TMR0H = 0u;
            TMR0L = 0u;
#ifdef IMNODES_GRAPH_ACTIVE
            timer_last = 0;
#endif
            for (i = 0u; i < UIP_CONNS; ++i) { uip_periodic(i); send_pending(); }
            if (++arp_ticks == 24u) { arp_ticks = 0u; uip_arp_timer(); }
        }
    }
}
