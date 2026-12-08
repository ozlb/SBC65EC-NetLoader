#ifndef BENCH_ETHERNET_H
#define BENCH_ETHERNET_H

void bench_ethernet_init(void);
/* Process at most one received frame per call. */
void bench_ethernet_poll(void);

#endif
