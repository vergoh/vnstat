#ifndef IFINFO_H
#define IFINFO_H

#include "iflist.h"

#if defined(BSD_VNSTAT)
#include <net/if.h>
#elif defined(CHECK_VNSTAT)
#include <ifaddrs.h>
#include <net/if.h>
#ifndef AF_LINK
#define AF_LINK 18
#endif
struct if_data {
	uint64_t ifi_ibytes;
	uint64_t ifi_obytes;
	uint64_t ifi_ipackets;
	uint64_t ifi_opackets;
	uint64_t ifi_baudrate;
};
#endif

int getifinfo(const char *iface);
int getifliststring(char **ifacelist, int showspeed);
int getiflist(iflist **ifl, const int getspeed, const int validate);
#if defined(__linux__) || defined(CHECK_VNSTAT)
int getiflist_linux(iflist **ifl, const int getspeed, const int validate);
#endif
#if defined(BSD_VNSTAT) || defined(CHECK_VNSTAT)
int getiflist_bsd(iflist **ifl, const int getspeed, const int validate);
#endif
int readproc(const char *iface);
int readsysclassnet(const char *iface);
#if defined(BSD_VNSTAT) || defined(CHECK_VNSTAT)
int getifdata(const char *iface, struct if_data *ifd);
int readifaddrs(const char *iface);
#endif
uint32_t getifspeed(const char *iface);
int isifavailable(const char *iface);
int isifvalid(const char *iface);
int istun(const char *iface);

#endif
