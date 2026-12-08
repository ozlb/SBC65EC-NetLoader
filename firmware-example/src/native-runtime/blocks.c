#include "native.h"

#include "kernels/integer_math.h"
#define IMN_TIMER_MS_STATE_TYPE ng_timer
#include "kernels/timers.h"

/* Thin target wrappers around the canonical ImNodes integer kernels. */
int32_t ng_add(int32_t a, int32_t b) { return imn_i32_add(a, b); }
int32_t ng_sub(int32_t a, int32_t b) { return imn_i32_sub(a, b); }
int32_t ng_mul(int32_t a, int32_t b) { return imn_i32_mul(a, b); }
int32_t ng_div(int32_t a, int32_t b) { return imn_i32_div(a, b); }
int32_t ng_mod(int32_t a, int32_t b) { return imn_i32_mod(a, b); }

void ng_ton(ng_timer *t, uint8_t input, uint8_t reset, int32_t preset, uint16_t step)
{ imn_timer_ms_step(t, 0, input, reset, preset, step); }
void ng_tof(ng_timer *t, uint8_t input, uint8_t reset, int32_t preset, uint16_t step)
{ imn_timer_ms_step(t, 1, input, reset, preset, step); }
void ng_tonr(ng_timer *t, uint8_t input, uint8_t reset, int32_t preset, uint16_t step)
{ imn_timer_ms_step(t, 2, input, reset, preset, step); }
void ng_tp(ng_timer *t, uint8_t input, uint8_t reset, int32_t preset, uint16_t step)
{ imn_timer_ms_step(t, 3, input, reset, preset, step); }

int32_t ng_shl(int32_t value, int32_t shift) { return imn_i32_shl(value, shift); }
int32_t ng_shr(int32_t value, int32_t shift) { return imn_i32_shr(value, shift); }
int32_t ng_clamp(int32_t low, int32_t value, int32_t high) { return imn_i32_clamp(low, value, high); }
uint8_t ng_check(int32_t value, int32_t reference, int32_t tolerance) { return imn_i32_check(value, reference, tolerance); }
