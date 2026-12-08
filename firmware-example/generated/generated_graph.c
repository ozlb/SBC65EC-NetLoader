/* Generated graph: direct C execution; no bytecode interpreter.
 * Online values are RAM parameters. See docs/native-code-runtime.md. */
#include "generated_graph.h"
static uint8_t p0;
static uint8_t p1;
static uint8_t p2;
static int32_t p3;
static uint8_t p4;
static uint8_t p5;
static int32_t p6;
static uint8_t n0_state;
static uint8_t n1_state;
static ng_timer n1;
static uint8_t n2_state;
static ng_timer n2;

void ng_init(void)
{
    ng_led = 0; ng_scans = ng_overruns = ng_clock_faults = ng_parameter_version = 0;
    ng_running = 1;
    p0 = 1L;
    p1 = 1L;
    p2 = 0L;
    p3 = 1000L;
    p4 = 1L;
    p5 = 0L;
    p6 = 500L;
    n0_state = 0;
    n1_state = 0;
    n1.elapsed = 0; n1.q = n1.previous = 0;
    n2_state = 0;
    n2.elapsed = 0; n2.q = n2.previous = 0;
}

void ng_scan(uint16_t milliseconds)
{
    (void)milliseconds;
    ng_led = 0;
    /* Node 0: SBC65EC. Preserve editor execution order. */
    if (p0) {
        n0_state = 2;
        ng_led = (n2.q) != 0;
    } else n0_state = 5;
    /* Node 1: TOn. Preserve editor execution order. */
    if (p1) {
        n1_state = 2;
        ng_ton(&n1, ((!(n1.q))) != 0, (p2) != 0, p3, milliseconds);
    } else n1_state = 5;
    /* Node 2: TOf. Preserve editor execution order. */
    if (p4) {
        n2_state = 2;
        ng_tof(&n2, (n1.q) != 0, (p5) != 0, p6, milliseconds);
    } else n2_state = 5;
}

/* Monitoring uses code-space tables of scalar RAM pointers. SDCC cannot
 * initialize code-space pointers to struct members, so timer member addresses
 * are resolved by a small accessor. No instruction interpreter is involved. */
#ifdef __SDCC
#define NG_DATA __data
#define NG_ROM __code
#else
#define NG_DATA
#define NG_ROM
#endif
typedef uint8_t NG_DATA * ng_address;
#define NG_ADDRESS(v) ((uint8_t NG_DATA *)&(v))
static NG_ROM const uint8_t symbol_kinds[] = {
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    4,
    1,
    2,
    1,
    2,
};
static ng_address symbol_address(uint16_t symbol)
{
    switch (symbol) {
    case 42: return NG_ADDRESS(n1.q);
    case 43: return NG_ADDRESS(n1.elapsed);
    case 44: return NG_ADDRESS(n2.q);
    case 45: return NG_ADDRESS(n2.elapsed);
    default: return 0;
    }
}
static NG_ROM const uint8_t parameter_kinds[] = {
    1,
    1,
    1,
    3,
    1,
    1,
    3,
};
static ng_address NG_ROM const parameter_addresses[] = {
    NG_ADDRESS(p0),
    NG_ADDRESS(p1),
    NG_ADDRESS(p2),
    NG_ADDRESS(p3),
    NG_ADDRESS(p4),
    NG_ADDRESS(p5),
    NG_ADDRESS(p6),
};
static ng_address NG_ROM const state_addresses[] = {
    NG_ADDRESS(n0_state),
    NG_ADDRESS(n1_state),
    NG_ADDRESS(n2_state),
};

static int32_t read_address(uint8_t kind, ng_address address)
{
    if (kind == 1) return *address;
    return *((int32_t NG_DATA *)address);
}
uint8_t ng_read(uint16_t symbol, int32_t *value)
{
    if (symbol >= NG_SYMBOL_COUNT) return 0;
    if (symbol >= 0u && symbol < 42u) { *value = ng_board_read((uint8_t)(symbol - 0u)); return 1; }
    *value = read_address(symbol_kinds[symbol], symbol_address(symbol)); return 1;
}
uint8_t ng_node_state(uint16_t node)
{
    return node < NG_NODE_COUNT ? *state_addresses[node] : 0;
}
uint8_t ng_parameter_read(uint16_t parameter, int32_t *value)
{
    if (parameter >= NG_PARAMETER_COUNT) return 0;
    *value = read_address(parameter_kinds[parameter], parameter_addresses[parameter]); return 1;
}
uint8_t ng_parameter_valid(uint16_t parameter, int32_t value)
{
    uint8_t kind;
    if (parameter >= NG_PARAMETER_COUNT) return 0;
    kind = parameter_kinds[parameter];
    if (kind == 1) return value == 0 || value == 1;
    if (kind == 3) return value >= 0;
    return 1;
}
void ng_parameter_write(uint16_t parameter, int32_t value)
{
    if (parameter >= NG_PARAMETER_COUNT) return;
    if (parameter_kinds[parameter] == 1) *parameter_addresses[parameter] = (uint8_t)value;
    else *((int32_t NG_DATA *)parameter_addresses[parameter]) = value;
}
