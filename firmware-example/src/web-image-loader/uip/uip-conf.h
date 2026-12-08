#ifndef UIP_CONF_H
#define UIP_CONF_H

typedef unsigned char u8_t;
typedef unsigned int u16_t;
typedef unsigned long u32_t;
typedef unsigned char uip_tcp_appstate_t;
typedef unsigned int uip_stats_t;

#define UIP_CONF_BYTE_ORDER UIP_LITTLE_ENDIAN
#ifdef ADC_HTTP_APP
#define UIP_CONF_MAX_CONNECTIONS 2
#define UIP_CONF_ACTIVE_OPEN 0
#define UIP_CONF_ARPTAB_SIZE 2
#else
#define UIP_CONF_MAX_CONNECTIONS 3
#define UIP_CONF_ARPTAB_SIZE 4
#endif
#define UIP_CONF_MAX_LISTENPORTS 1
#define UIP_CONF_BUFFER_SIZE 248
#define UIP_CONF_RECEIVE_WINDOW 176
#if defined(IMNODES_RUNTIME) || defined(IMNODES_NATIVE)
typedef unsigned char uip_udp_appstate_t;
#define UIP_CONF_UDP 1
#define UIP_CONF_UDP_CONNS 1
#define UIP_CONF_UDP_CHECKSUMS 1
#ifdef IMNODES_NATIVE
void ng_udp_appcall(void);
#define UIP_UDP_APPCALL ng_udp_appcall
#else
void rt_udp_appcall(void);
#define UIP_UDP_APPCALL rt_udp_appcall
#endif
#else
#define UIP_CONF_UDP 0
#endif

#ifdef ADC_HTTP_APP
void http_appcall(void);
#define UIP_APPCALL http_appcall
#else
void ftp_appcall(void);
#define UIP_APPCALL ftp_appcall
#endif

#endif

