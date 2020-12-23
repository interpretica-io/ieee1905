
#ifndef NETIF_UTIL_H
#define NETIF_UTIL_H


#include <libubox/list.h>
#include <arpa/inet.h>


int timeradd_msecs(struct timeval *a, unsigned long msecs, struct timeval *res);
void get_random_bytes(int num, uint8_t *buf);
void bufprintf(uint8_t *buf, int len, const char *label);

typedef unsigned int ifstatus_t;
typedef unsigned char ifopstatus_t;

//getifaddrs()
//unsigned int if_nametoindex(const char *ifname);
//char *if_indextoname(unsigned int ifindex, char *ifname);

int if_gethwaddr(const char *ifname, uint8_t *hwaddr);
int if_sethwaddr(const char *ifname, uint8_t *hwaddr);
int if_getflags(const char *ifname, uint32_t *flags);
int if_setflags(const char *ifname, uint32_t flags);
int if_getoperstate(const char *ifname, ifopstatus_t *opstatus);
int if_setoperstate(const char *ifname, ifopstatus_t opstatus);
int if_isloopback(const char *ifname);
int if_isbridge(const char *ifname);
int if_isbridge_interface(const char *ifname);

struct if_stats {
	uint64_t rx_packets;
	uint64_t tx_packets;
	uint64_t rx_bytes;
	uint64_t tx_bytes;
	uint64_t rx_errors;
	uint64_t tx_errors;
	uint64_t rx_dropped;
	uint64_t tx_dropped;
	uint64_t rx_errors_crc;
};

int if_getstats(const char *ifname, struct if_stats *s);

struct ip_address {
	int family;	/* AF_INET or AF_INET6 */
	union {
		struct in_addr ip4;
		struct in6_addr ip6;
	} addr;
};

int if_getaddrs(const char *ifname, struct ip_address *addrs, int *num_addrs);


enum if_mediatype {
	IF_MEDIA_ETH,
	IF_MEDIA_WIFI,
	IF_MEDIA_PLD,
	IF_MEDIA_MOCA,
	IF_MEDIA_UNKNOWN,
};

int if_getmediatype(const char *ifname, enum if_mediatype *mtype);

int br_add(const char *brname);
int br_del(const char *brname);
int br_addif(const char *brname, const char *ifname);
int br_delif(const char *brname, const char *ifname);
int br_get_iflist(const char *brname, int *num, char ifs[][16]);


int macvlan_addif(const char *ifname, const char *ifnew, uint8_t *macaddr,
		  const char *mode);
int macvlan_delif(const char *ifname);

#define MACFMT		"%02x:%02x:%02x:%02x:%02x:%02x"
#define MAC2STR(_m)	(_m)[0], (_m)[1], (_m)[2], (_m)[3], (_m)[4], (_m)[5]




#ifndef list_flush
#define list_flush(head, type, member)					\
do {									\
	type *__p, *__tmp;						\
									\
	if (!list_empty(head))						\
		list_for_each_entry_safe(__p, __tmp, head, member) {	\
			list_del(&__p->member);				\
			free(__p);					\
		}							\
} while (0)
#endif

#endif /* NETIF_UTIL_H */
