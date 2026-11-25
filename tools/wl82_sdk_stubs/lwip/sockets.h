#ifndef WL82_STUB_LWIP_SOCKETS_H
#define WL82_STUB_LWIP_SOCKETS_H

#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>

static inline int lwip_close(int fd) { return close(fd); }

#endif
