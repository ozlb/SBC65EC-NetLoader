#include "native.h"
#include "generated_graph.h"

uint8_t ng_running, ng_led;
uint32_t ng_scans, ng_overruns, ng_clock_faults, ng_parameter_version;
uint16_t ng_last_scan_ticks, ng_max_scan_ticks;
static uint16_t analog[12];
static uint8_t digital[5];

/* Hardware values are separate from generated graph variables. Unused board
 * outputs consume no graph slots. No interpreter/program tables live in RAM. */
int32_t ng_board_read(uint8_t channel)
{
    if (channel < 12) return analog[channel];
    channel -= 12;
    if (channel < 6) return (digital[0] >> channel) & 1u;
    channel -= 6;
    if (channel < 8) return (digital[1] >> channel) & 1u;
    channel -= 8;
    if (channel < 3) return (digital[2] >> channel) & 1u;
    if (channel == 3) return (digital[2] >> 5) & 1u;
    channel -= 4;
    if (channel < 8) return (digital[3] >> channel) & 1u;
    channel -= 8;
    return channel < 4 ? (digital[4] >> channel) & 1u : 0;
}
void ng_sample(uint8_t channel, uint16_t value)
{
    if (channel < 12) analog[channel] = value;
}
void ng_ports(uint8_t a, uint8_t b, uint8_t c, uint8_t f, uint8_t g)
{
    digital[0] = a; digital[1] = b; digital[2] = c; digital[3] = f; digital[4] = g;
}
void ng_run(uint8_t running)
{
    ng_running = running != 0;
    if (!ng_running) ng_led = 0;
}
void ng_clock_step(uint16_t milliseconds)
{
    if (!ng_running) return;
    if (milliseconds > 20) ++ng_overruns;
    ++ng_scans;
    ng_scan(milliseconds);
}
