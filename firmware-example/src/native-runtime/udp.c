#include "uip.h"
#include "native.h"

/* Same uIP endpoint/ownership discipline as the proven bytecode transport. */
void ng_udp_init(void)
{
    struct uip_udp_conn *connection = uip_udp_new(0, 0);
    if (connection) uip_udp_bind(connection, HTONS(47072u));
}
void ng_udp_release(void)
{
    uip_udp_conns[0].ripaddr[0] = uip_udp_conns[0].ripaddr[1] = 0;
    uip_udp_conns[0].rport = 0;
}
void ng_udp_appcall(void)
{
    uint8_t size;
    struct uip_udpip_hdr *header = (struct uip_udpip_hdr *)&uip_buf[UIP_LLH_LEN];
    if (!uip_newdata() || uip_datalen() > 20u) return;
    uip_ipaddr_copy(uip_udp_conn->ripaddr, header->srcipaddr);
    uip_udp_conn->rport = header->srcport;
    size = ng_packet((uint8_t *)uip_appdata, (uint8_t)uip_datalen());
    if (size) uip_udp_send(size);
}
