#ifndef ADC_CONVERT_H
#define ADC_CONVERT_H
/* Exactly round(sample * 500 / 1023), without 32-bit multiplication/division.
 * sample=2*k or 2*k+1 reduces the correction numerator to at most 12264. */
static unsigned int adc_hundredths(unsigned int sample)
{
    unsigned int half = sample >> 1;
    return half - (half * 23u + ((sample & 1u) ? 11u : 511u)) / 1023u;
}
#endif
