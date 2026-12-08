#ifndef IMNODES_TIMERS_H
#define IMNODES_TIMERS_H
#include <stdint.h>
#ifdef __SDCC
#define IMN_TIMER_LOCAL static
#else
#define IMN_TIMER_LOCAL static inline
#endif

#ifdef IMN_TIMER_MS_STATE_TYPE
typedef IMN_TIMER_MS_STATE_TYPE imn_timer_ms;
#else
typedef struct { int32_t elapsed; uint8_t q, previous; } imn_timer_ms;
#endif
/* One timer state machine instantiated for desktop seconds and PIC milliseconds.
 * Kinds: 0=TOn, 1=TOf, 2=TOnR, 3=TP. Reset retains the node output equations.
 * See ../../../../docs/firmware-example.md. */
#define IMN_TIMER_DEFINE(NAME, TYPE, STEP, ADVANCE) \
IMN_TIMER_LOCAL void NAME##_step(NAME *t, uint8_t kind, uint8_t input, \
    uint8_t reset, TYPE preset, STEP step) \
{ \
    if (reset) t->elapsed = 0; \
    else if (kind == 1) { \
        if (input) t->elapsed = preset; \
        else if (t->elapsed > 0) { \
            t->elapsed = t->elapsed <= step ? 0 : t->elapsed - step; \
            if (t->elapsed > preset) t->elapsed = 0; \
        } \
    } else if (kind == 3) { \
        if ((input && !t->previous) || t->q) t->elapsed = ADVANCE(t->elapsed, preset, step); \
        else t->elapsed = 0; \
    } else if (input && t->elapsed < preset) t->elapsed = ADVANCE(t->elapsed, preset, step); \
    else if (!input && kind == 0) t->elapsed = 0; \
    if (kind == 0) t->q = input && t->elapsed >= preset; \
    else if (kind == 1) t->q = input || t->elapsed > 0; \
    else if (kind == 2) t->q = t->elapsed >= preset; \
    else t->q = t->elapsed > 0 && t->elapsed < preset; \
    t->previous = input; \
}
/* Clamp before addition so a valid millisecond preset never overflows. */
IMN_TIMER_LOCAL int32_t imn_timer_ms_advance(int32_t elapsed, int32_t preset, uint16_t step)
{
    if (elapsed < 0 || elapsed >= preset || preset - elapsed <= step) return preset;
    return elapsed + step;
}
IMN_TIMER_DEFINE(imn_timer_ms, int32_t, uint16_t, imn_timer_ms_advance)
#ifndef __SDCC
/* Desktop keeps its original double seconds; PIC does not link floating point. */
typedef struct { double elapsed; uint8_t q, previous; } imn_timer_seconds;
IMN_TIMER_LOCAL double imn_timer_seconds_advance(double elapsed, double preset, double step)
{
    elapsed += step;
    return elapsed > preset ? preset : elapsed;
}
IMN_TIMER_DEFINE(imn_timer_seconds, double, double, imn_timer_seconds_advance)
#endif
#undef IMN_TIMER_DEFINE
#undef IMN_TIMER_LOCAL
#endif
