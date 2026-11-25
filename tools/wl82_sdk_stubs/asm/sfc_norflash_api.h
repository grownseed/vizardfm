#ifndef WL82_STUB_NORFLASH_H
#define WL82_STUB_NORFLASH_H

#include <stdint.h>
#include <stddef.h>

#define IOCTL_ERASE_SECTOR 1u

int norflash_read(void *dev, void *buf, size_t len, uint32_t offset);
int norflash_write(void *dev, void *buf, size_t len, uint32_t offset);
int norflash_ioctl(void *dev, uint32_t cmd, uint32_t arg);

#endif
