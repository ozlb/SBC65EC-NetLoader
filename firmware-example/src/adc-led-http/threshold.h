#ifndef ADC_THRESHOLD_H
#define ADC_THRESHOLD_H
static unsigned char adc_threshold_state(unsigned int sample, unsigned char previous)
{
    if (sample >= 528u) return 1u;
    if (sample <= 496u) return 0u;
    return previous;
}
#endif
