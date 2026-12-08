#include <pic18f6627.h>
#include "bench-ethernet.h"
#include "example-config.h"

#if defined(WEB_IMAGE_LOADER) || defined(ADC_HTTP_APP)
#define NETWORK_UIP
#include "loader.h"
#include "uip.h"
#endif

/* RTL8019AS on the SBC65EC: RE0-4 address, RE5 IOR, RE6 IOW,
 * RE7 reset, PORTD data, RG4 IOCHRDY. */
enum {
    CMD, PSTART, PSTOP, BOUNDARY, TX_PAGE, TX_SIZE_LO, TX_SIZE_HI, NIC_STATUS,
    DMA_ADDR_LO, DMA_ADDR_HI, DMA_SIZE_LO, DMA_SIZE_HI,
    RX_MODE, TX_MODE, DATA_MODE, INT_MASK,
    DATA_PORT, RESET_PORT = 0x1f
};
enum {
    READ_STROBE = 0x20, WRITE_STROBE = 0x40, NIC_RESET = 0x80,
    TX_FIRST = 0x40, RX_FIRST = 0x46, RX_LIMIT = 0x60,
    DMA_DONE = 0x40, RX_OVERRUN = 0x10,
    ETH_HEADER = 14, ARP_FRAME = 42, MIN_FRAME = 60,
    UDP_HEADER = 8
};

#define RESET_PORT_UDP 54123u

/* Use the bench board's MAC and static address for the reset test. */
static const unsigned char mac_address[] = {0, 4, 0xa3, 0, 0, 0};
#ifndef WEB_IMAGE_LOADER
static const unsigned char ipv4_address[] = {192, 168, 50, 99};
static const unsigned char reset_command[] = EXAMPLE_RESET_COMMAND;
#endif
#ifndef NETWORK_UIP
static unsigned char frame[96];
#else
#define frame uip_buf
#endif

/* Bound IOCHRDY waits so a stalled NIC cannot stop the ADC loop indefinitely. */
static void wait_for_nic(void)
{
    unsigned char remaining = 255u;
    while ((PORTG & 0x10u) == 0u && --remaining != 0u) {
    }
}

static void nic_write(unsigned char reg, unsigned char data)
{
    LATE = (LATE & 0xe0u) | reg;
    LATD = data;
    TRISD = 0u;
    LATE &= (unsigned char)~WRITE_STROBE;
    wait_for_nic();
    LATE |= WRITE_STROBE;
    TRISD = 0xffu;
}

static unsigned char nic_read(unsigned char reg)
{
    unsigned char data;
    LATE = (LATE & 0xe0u) | reg;
    LATE &= (unsigned char)~READ_STROBE;
    wait_for_nic();
    data = PORTD;
    LATE |= READ_STROBE;
    return data;
}

static void settle_nic(void)
{
    unsigned int ticks;
    for (ticks = 24000u; ticks != 0u; --ticks) {
        __asm
            clrwdt
        __endasm;
    }
}

void bench_ethernet_init(void)
{
    unsigned char index;

    TRISD = 0xffu;
    TRISG |= 0x10u;
    LATE = NIC_RESET | READ_STROBE | WRITE_STROBE;
    TRISE = 0u;
    settle_nic();
    LATE &= (unsigned char)~NIC_RESET;
    settle_nic();
    nic_write(RESET_PORT, nic_read(RESET_PORT));
    settle_nic();

    nic_write(CMD, 0x21u);
    nic_write(DATA_MODE, 0x08u);
    nic_write(DMA_SIZE_LO, 0u);
    nic_write(DMA_SIZE_HI, 0u);
    nic_write(RX_MODE, 0x04u);
    nic_write(TX_MODE, 0x02u);
    nic_write(TX_PAGE, TX_FIRST);
    /* Reserve the first six NIC pages for TX and use the rest as the RX ring. */
    nic_write(PSTART, RX_FIRST);
    nic_write(PSTOP, RX_LIMIT);
    nic_write(BOUNDARY, RX_LIMIT - 1u);
    nic_write(NIC_STATUS, 0xffu);
    nic_write(INT_MASK, 0u);

    nic_write(CMD, 0x61u);
    for (index = 0u; index < sizeof mac_address; ++index) {
        nic_write(1u + index, mac_address[index]);
    }
    nic_write(7u, RX_FIRST);
    for (index = 8u; index < 16u; ++index) {
        nic_write(index, 0u);
    }
    nic_write(CMD, 0x22u);
    nic_write(TX_MODE, 0u);
}

static void start_dma(unsigned char page, unsigned char length, unsigned char command)
{
    nic_write(CMD, 0x22u);
    nic_write(NIC_STATUS, DMA_DONE);
    nic_write(DMA_ADDR_LO, 0u);
    nic_write(DMA_ADDR_HI, page);
    nic_write(DMA_SIZE_LO, length);
    nic_write(DMA_SIZE_HI, 0u);
    nic_write(CMD, command);
}

#ifndef WEB_IMAGE_LOADER
static unsigned int be16(const unsigned char *data)
{
    return ((unsigned int)data[0] << 8) | data[1];
}

static unsigned char matches(const unsigned char *data, const unsigned char *expected,
                             unsigned char length)
{
    unsigned char i;
    for (i = 0u; i < length; ++i) {
        if (data[i] != expected[i]) {
            return 0u;
        }
    }
    return 1u;
}

#ifndef NETWORK_UIP
static void reply_to_arp(void)
{
    unsigned char i;
    unsigned char remaining = 255u;
    if ((nic_read(CMD) & 0x04u) != 0u) {
        return;
    }

    /* Move the requester's MAC and IP to the reply destination fields. */
    for (i = 0u; i < sizeof mac_address; ++i) {
        frame[i] = frame[22u + i];
        frame[32u + i] = frame[22u + i];
        frame[6u + i] = mac_address[i];
        frame[22u + i] = mac_address[i];
    }
    for (i = 0u; i < sizeof ipv4_address; ++i) {
        frame[38u + i] = frame[28u + i];
        frame[28u + i] = ipv4_address[i];
    }
    frame[21] = 2u;
    for (i = ARP_FRAME; i < MIN_FRAME; ++i) {
        frame[i] = 0u;
    }

    start_dma(TX_FIRST, MIN_FRAME, 0x12u);
    for (i = 0u; i < MIN_FRAME; ++i) {
        nic_write(DATA_PORT, frame[i]);
    }
    while ((nic_read(NIC_STATUS) & DMA_DONE) == 0u) {
        if (--remaining == 0u) {
            nic_write(CMD, 0x22u);
            return;
        }
    }
    nic_write(CMD, 0x22u);
    nic_write(TX_PAGE, TX_FIRST);
    nic_write(TX_SIZE_LO, MIN_FRAME);
    nic_write(TX_SIZE_HI, 0u);
    nic_write(CMD, 0x26u);
}

#endif
static void handle_ipv4(unsigned char frame_length)
{
    unsigned char header_length;
    unsigned int ip_length;
    unsigned int udp_length;
    const unsigned char *udp;
    const unsigned char *payload;
    const unsigned char command_length = sizeof reset_command - 1u;

    /* The bench receiver expects one complete, unfragmented IPv4 UDP request. */
    if (frame_length < ETH_HEADER + 20u + UDP_HEADER ||
        (frame[14] >> 4) != 4u || frame[23] != 17u ||
        (be16(frame + 20u) & 0x3fffu) != 0u ||
        !matches(frame + 30u, ipv4_address, sizeof ipv4_address)) {
        return;
    }
    header_length = (frame[14] & 15u) * 4u;
    ip_length = be16(frame + 16u);
    if (header_length < 20u || ip_length < header_length + UDP_HEADER ||
        ip_length > frame_length - ETH_HEADER) {
        return;
    }
    udp = frame + ETH_HEADER + header_length;
    udp_length = be16(udp + 4u);
    if (be16(udp + 2u) != RESET_PORT_UDP ||
        udp_length > ip_length - header_length ||
        (udp_length != UDP_HEADER + command_length &&
         udp_length != UDP_HEADER + command_length + 1u)) {
        return;
    }
    payload = udp + UDP_HEADER;
    if (!matches(payload, reset_command, command_length) ||
        (udp_length == UDP_HEADER + command_length + 1u &&
         payload[command_length] != 0u)) {
        return;
    }

    /* Leave the NIC bus idle before handing control back to BLN. */
    LATE = NIC_RESET | READ_STROBE | WRITE_STROBE;
    settle_nic();
    LATE &= (unsigned char)~NIC_RESET;
    TRISD = TRISE = TRISG = 0xffu;
    __asm
        reset
    __endasm;
}

#endif
#ifdef NETWORK_UIP
void loader_send_frame(const unsigned char *data, unsigned char length)
{
    unsigned char i;
    unsigned char count = length < MIN_FRAME ? MIN_FRAME : length;
    unsigned char remaining = 255u;

    while ((nic_read(CMD) & 0x04u) != 0u) {
        if (--remaining == 0u) return;
    }
    start_dma(TX_FIRST, count, 0x12u);
    for (i = 0u; i < count; ++i) {
        nic_write(DATA_PORT, i < length ? data[i] : 0u);
    }
    remaining = 255u;
    while ((nic_read(NIC_STATUS) & DMA_DONE) == 0u) {
        if (--remaining == 0u) {
            nic_write(CMD, 0x22u);
            return;
        }
    }
    nic_write(CMD, 0x22u);
    nic_write(TX_PAGE, TX_FIRST);
    nic_write(TX_SIZE_LO, count);
    nic_write(TX_SIZE_HI, 0u);
    nic_write(CMD, 0x26u);
}
#endif

void bench_ethernet_poll(void)
{
    unsigned char page, current, next, rx_status, i, read_count;
    unsigned int rx_count;

    if ((nic_read(NIC_STATUS) & RX_OVERRUN) != 0u) {
        bench_ethernet_init();
        return;
    }
    /* BOUNDARY marks the last consumed page and CURR marks the producer. */
    page = nic_read(BOUNDARY) + 1u;
    if (page == RX_LIMIT) {
        page = RX_FIRST;
    }
    nic_write(CMD, 0x62u);
    current = nic_read(7u);
    nic_write(CMD, 0x22u);
    if (page == current) {
        return;
    }
    if (page < RX_FIRST || page >= RX_LIMIT ||
        current < RX_FIRST || current >= RX_LIMIT) {
        bench_ethernet_init();
        return;
    }

    /* Read only the frame prefix that fits in one remote DMA page. */
#ifdef NETWORK_UIP
    start_dma(page, (unsigned char)(UIP_BUFSIZE + 4u), 0x0au);
#else
    start_dma(page, sizeof frame + 4u, 0x0au);
#endif
    rx_status = nic_read(DATA_PORT);
    next = nic_read(DATA_PORT);
    rx_count = nic_read(DATA_PORT);
    rx_count |= (unsigned int)nic_read(DATA_PORT) << 8;
#ifdef NETWORK_UIP
    for (i = 0u; i < UIP_BUFSIZE; ++i) {
#else
    for (i = 0u; i < sizeof frame; ++i) {
#endif
        frame[i] = nic_read(DATA_PORT);
    }
    nic_write(CMD, 0x22u);
    if (next < RX_FIRST || next >= RX_LIMIT || next == page) {
        bench_ethernet_init();
        return;
    }
    nic_write(BOUNDARY, next == RX_FIRST ? RX_LIMIT - 1u : next - 1u);
    if ((rx_status & 0x0fu) != 1u || rx_count < ARP_FRAME + 4u) {
        return;
    }
    rx_count -= 4u; /* Omit the frame CRC. */
#ifdef NETWORK_UIP
    if (rx_count <= UIP_BUFSIZE) {
        read_count = (unsigned char)rx_count;
#ifdef ADC_HTTP_APP
        if (be16(frame + 12u) == 0x0800u) handle_ipv4(read_count);
#endif
        loader_network_frame(read_count);
    }
#else
    read_count = rx_count > sizeof frame ? sizeof frame : (unsigned char)rx_count;

    if (be16(frame + 12u) == 0x0806u && be16(frame + 14u) == 1u &&
        be16(frame + 16u) == 0x0800u && frame[18] == 6u && frame[19] == 4u &&
        be16(frame + 20u) == 1u &&
        matches(frame + 38u, ipv4_address, sizeof ipv4_address)) {
        reply_to_arp();
    } else if (be16(frame + 12u) == 0x0800u) {
        handle_ipv4(read_count);
    }
#endif
}


