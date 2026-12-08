#ifndef IMNODES_INTEGER_MATH_H
#define IMNODES_INTEGER_MATH_H
#include <stdint.h>
#ifdef __SDCC
#define IMN_MATH_LOCAL static
#else
#define IMN_MATH_LOCAL static inline
#endif
/* Canonical C kernels used by ImNodes and copied into the PIC build.
 * See ../../../../docs/firmware-example.md. */
IMN_MATH_LOCAL int32_t imn_i32_bits(uint32_t bits)
{
    /* Convert the two's-complement bit pattern without signed overflow. */
    return bits <= INT32_MAX ? (int32_t)bits : -1 - (int32_t)(~bits);
}
/* Integer arithmetic wraps modulo 2^32 on every target. */
IMN_MATH_LOCAL int32_t imn_i32_add(int32_t a, int32_t b)
{ return imn_i32_bits((uint32_t)a + (uint32_t)b); }
IMN_MATH_LOCAL int32_t imn_i32_sub(int32_t a, int32_t b)
{ return imn_i32_bits((uint32_t)a - (uint32_t)b); }
IMN_MATH_LOCAL int32_t imn_i32_mul(int32_t a, int32_t b)
{ return imn_i32_bits((uint32_t)a * (uint32_t)b); }
/* Division by zero returns zero; the minimum/-1 case wraps. */
IMN_MATH_LOCAL int32_t imn_i32_div(int32_t a, int32_t b)
{
    if (!b) return 0;
    if (b == -1) return imn_i32_sub(0, a);
    return a / b;
}
/* The exceptional division cases have a zero remainder. */
IMN_MATH_LOCAL int32_t imn_i32_mod(int32_t a, int32_t b)
{ return !b || b == -1 ? 0 : a % b; }
/* Word shifts mask the count as in ImNodes; right shift extends the sign. */
IMN_MATH_LOCAL int32_t imn_i32_shl(int32_t value, int32_t shift)
{ return imn_i32_bits((uint32_t)value << ((uint32_t)shift & 31u)); }
IMN_MATH_LOCAL int32_t imn_i32_shr(int32_t value, int32_t shift)
{
    uint8_t count = (uint8_t)((uint32_t)shift & 31u);
    uint32_t bits = (uint32_t)value;
    if (!count) return value;
    bits >>= count;
    if (value < 0) bits |= UINT32_MAX << (32u - count);
    return imn_i32_bits(bits);
}
IMN_MATH_LOCAL int32_t imn_i32_clamp(int32_t a, int32_t value, int32_t b)
{
    int32_t low = a < b ? a : b, high = a > b ? a : b;
    return value < low ? low : value > high ? high : value;
}
/* Six tolerance-band comparisons, without a 64-bit support library on PIC.
 * Unsigned distance spans the full signed range, including abs(INT32_MIN). */
IMN_MATH_LOCAL uint8_t imn_i32_check(int32_t value, int32_t reference, int32_t tolerance)
{
    uint32_t magnitude = tolerance < 0 ? 0u - (uint32_t)tolerance : (uint32_t)tolerance;
    uint8_t below = value < reference && (uint32_t)reference - (uint32_t)value > magnitude;
    uint8_t above = value > reference && (uint32_t)value - (uint32_t)reference > magnitude;
    return (below ? 1u : 0u) | (!above ? 2u : 0u) | (!below && !above ? 4u : 0u) |
        (below || above ? 8u : 0u) | (!below ? 16u : 0u) | (above ? 32u : 0u);
}
#undef IMN_MATH_LOCAL
#endif
