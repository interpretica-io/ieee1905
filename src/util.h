
#ifndef NETIF_UTIL_H
#define NETIF_UTIL_H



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

extern int if_getmediatype(const char *ifname, char *mtype);

extern int br_add(const char *brname);
extern int br_del(const char *brname);
extern int br_add_if(const char *brname, const char *ifname);
extern int br_del_if(const char *brname, const char *ifname);
extern int br_get_iflist(const char *brname, int *num, char ifs[][16]);



#define MACFMT		"%02x:%02x:%02x:%02x:%02x:%02x"
#define MAC2STR(_m)	(_m)[0], (_m)[1], (_m)[2], (_m)[3], (_m)[4], (_m)[5]


#endif /* NETIF_UTIL_H */
