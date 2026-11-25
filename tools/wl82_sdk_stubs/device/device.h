#ifndef WL82_STUB_DEVICE_H
#define WL82_STUB_DEVICE_H

#include <stddef.h>

void *dev_open(const char *name, void *arg);
int   dev_write(void *dev, void *buf, size_t len);

#endif
