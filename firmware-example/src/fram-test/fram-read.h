#ifndef FRAM_READ_H
#define FRAM_READ_H
void fram_read_init(void);
unsigned char fram_read_status(unsigned char *status);
unsigned char fram_read_block(unsigned int address, unsigned char *data, unsigned char length);
#endif
