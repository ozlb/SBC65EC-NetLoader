#ifndef EEPROM_READ_H
#define EEPROM_READ_H
void web_eeprom_init(void);
unsigned char web_eeprom_read(unsigned int address, unsigned char *data, unsigned char length);
#endif
