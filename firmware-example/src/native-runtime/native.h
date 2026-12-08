#ifndef IMNODES_NATIVE_H
#define IMNODES_NATIVE_H
#include <stdint.h>

/* Generated-C contract: ../../../docs/firmware-example.md. */
typedef struct { int32_t elapsed; uint8_t q, previous; } ng_timer;
extern uint8_t ng_running, ng_led;
extern uint32_t ng_scans, ng_overruns, ng_clock_faults, ng_parameter_version;
extern uint16_t ng_last_scan_ticks, ng_max_scan_ticks;
void ng_init(void);
void ng_scan(uint16_t milliseconds);
uint8_t ng_read(uint16_t symbol, int32_t *value);
uint8_t ng_parameter_read(uint16_t parameter, int32_t *value);
uint8_t ng_parameter_valid(uint16_t parameter, int32_t value);
void ng_parameter_write(uint16_t parameter, int32_t value);
uint8_t ng_node_state(uint16_t node);
int32_t ng_board_read(uint8_t channel);
void ng_run(uint8_t running);
void ng_clock_step(uint16_t milliseconds);
void ng_sample(uint8_t channel, uint16_t value);
void ng_ports(uint8_t a, uint8_t b, uint8_t c, uint8_t f, uint8_t g);
uint8_t ng_packet(uint8_t *packet, uint8_t length);
void ng_udp_init(void);
void ng_udp_release(void);
void ng_udp_appcall(void);

/* Pure block kernels: timer equations reuse the objAutomation-derived helpers;
 * arithmetic follows the already qualified integer Math implementation. */
int32_t ng_shl(int32_t value, int32_t shift);
int32_t ng_shr(int32_t value, int32_t shift);
int32_t ng_clamp(int32_t low, int32_t value, int32_t high);
uint8_t ng_check(int32_t value, int32_t reference, int32_t tolerance);
int32_t ng_add(int32_t a, int32_t b);
int32_t ng_sub(int32_t a, int32_t b);
int32_t ng_mul(int32_t a, int32_t b);
int32_t ng_div(int32_t a, int32_t b);
int32_t ng_mod(int32_t a, int32_t b);
void ng_ton(ng_timer *timer, uint8_t input, uint8_t reset, int32_t preset, uint16_t step);
void ng_tof(ng_timer *timer, uint8_t input, uint8_t reset, int32_t preset, uint16_t step);
void ng_tonr(ng_timer *timer, uint8_t input, uint8_t reset, int32_t preset, uint16_t step);
void ng_tp(ng_timer *timer, uint8_t input, uint8_t reset, int32_t preset, uint16_t step);
#endif
