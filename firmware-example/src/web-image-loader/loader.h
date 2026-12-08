#ifndef LOADER_H
#define LOADER_H

void loader_network_frame(unsigned char length);
void loader_send_frame(const unsigned char *data, unsigned char length);

#endif
