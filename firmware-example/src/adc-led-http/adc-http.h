#ifndef ADC_HTTP_H
#define ADC_HTTP_H
void adc_http_init(void);
void adc_http_sample(unsigned char channel, unsigned int sample);
void http_appcall(void);
#endif
