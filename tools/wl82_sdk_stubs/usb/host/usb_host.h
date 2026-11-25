#ifndef WL82_STUB_USB_HOST_H
#define WL82_STUB_USB_HOST_H

int usb_host_mount(int id, int retry, int reset_delay, int mount_timeout);
int usb_host_unmount(int id);

#endif
