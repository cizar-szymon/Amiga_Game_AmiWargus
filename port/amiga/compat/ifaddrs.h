/* AmiWargus: stand-in for <ifaddrs.h>, which the AmigaOS network headers do not have.
   getifaddrs() reports no interfaces; the engine then has no local addresses to list.
   The network game is not part of the first version. */
#ifndef AMIW_IFADDRS_H
#define AMIW_IFADDRS_H

#include <sys/socket.h>

/* missing in the AmigaOS netinet/in.h */
#ifndef INADDR_LOOPBACK
#define INADDR_LOOPBACK 0x7f000001UL
#endif

struct ifaddrs {
    struct ifaddrs *ifa_next;
    char *ifa_name;
    unsigned int ifa_flags;
    struct sockaddr *ifa_addr;
    struct sockaddr *ifa_netmask;
    struct sockaddr *ifa_broadaddr;
    void *ifa_data;
};

#ifdef __cplusplus
extern "C" {
#endif

static inline int getifaddrs(struct ifaddrs **ifap)
{
    *ifap = 0;
    return -1;
}

static inline void freeifaddrs(struct ifaddrs *ifa)
{
    (void)ifa;
}

#ifdef __cplusplus
}
#endif

#endif
