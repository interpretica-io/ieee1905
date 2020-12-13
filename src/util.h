
#ifndef NETIF_UTIL_H
#define NETIF_UTIL_H


#include <libubox/list.h>


int timeradd_msecs(struct timeval *a, unsigned long msecs, struct timeval *res);
void get_random_bytes(int num, uint8_t *buf);
void bufprintf(uint8_t *buf, int len, const char *label);



typedef unsigned int ifstatus_t;
typedef unsigned char ifopstatus_t;

//getifaddrs()
//extern unsigned int if_nametoindex(const char *ifname);
//extern char *if_indextoname(unsigned int ifindex, char *ifname);

extern int if_gethwaddr(const char *ifname, uint8_t *hwaddr);
extern int if_sethwaddr(const char *ifname, uint8_t *hwaddr);
extern int if_getflags(const char *ifname, uint32_t *flags);
extern int if_setflags(const char *ifname, uint32_t flags);
extern int if_getoperstate(const char *ifname, ifopstatus_t *opstatus);
extern int if_setoperstate(const char *ifname, ifopstatus_t opstatus);
extern int if_isloopback(const char *ifname);
extern int if_isbridge(const char *ifname);


enum if_mediatype {
	IF_MEDIA_ETH,
	IF_MEDIA_WIFI,
	IF_MEDIA_PLD,
	IF_MEDIA_MOCA,
	IF_MEDIA_UNKNOWN,
};

extern int if_getmediatype(const char *ifname, enum if_mediatype *mtype);

extern int br_add(const char *brname);
extern int br_del(const char *brname);
extern int br_addif(const char *brname, const char *ifname);
extern int br_delif(const char *brname, const char *ifname);
extern int br_get_iflist(const char *brname, int *num, char ifs[][16]);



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
