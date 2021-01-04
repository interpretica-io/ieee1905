
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <stdarg.h>
#include <ctype.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include <net/if.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netlink/genl/genl.h>
#include <netlink/genl/ctrl.h>
#include <netlink/route/link.h>
#include <netlink/route/addr.h>
#include <netlink/route/link/bridge.h>
#include <netlink/route/link/macvlan.h>

#include "util.h"

/* TODO: move following three functions to separate file */
int timeradd_msecs(struct timeval *a, unsigned long msecs, struct timeval *res)
{
	if (res) {
		struct timeval t = { 0 };

		if (msecs > 1000) {
			t.tv_sec += msecs / 1000;
			t.tv_usec = (msecs % 1000) * 1000;
		} else {
			t.tv_usec = msecs * 1000;
		}

		timeradd(a, &t, res);
		return 0;
	}

	return -1;
}

void get_random_bytes(int num, uint8_t *buf)
{
	unsigned int seed = (unsigned int)time(NULL);
	int i;

	srand(seed);
	for (i = 0; i < num; i++)
		buf[i] = rand_r(&seed) & 0xff;
}

void bufprintf(uint8_t *buf, int len, const char *label)
{
	int rows, residue;
	int i;
	int k;

	if (label)
		fprintf(stderr, "---- %s ----\n", label);

	rows = len / 16;

	for (k = 0; k < rows; k++) {
		fprintf(stderr, "\n   0x%08x | ", k * 16);

		for (i = 0; i < 16; i++) {
			if (!(i % 4))
				fprintf(stderr, "  ");

			fprintf(stderr, "%02x ", buf[k*16 + i] & 0xff);
		}

		fprintf(stderr, "%8c", ' ');
		for (i = 0; i < 16; i++) {
			fprintf(stderr, "%c ",
				isalnum(buf[k*16 + i] & 0xff) ? buf[k*16 + i] : '.');
		}
	}

	residue = len % 16;
	k = len - len % 16;

	if (residue) {
		fprintf(stderr, "\n   0x%08x | ", rows * 16);
		for (i = k; i < len; i++) {
			if (!(i % 4))
				fprintf(stderr, "  ");

			fprintf(stderr, "%02x ", buf[i] & 0xff);
		}

		for (i = residue; i < 16; i++) {
			if (!(i % 4))
				fprintf(stderr, "  ");

			fprintf(stderr, "%s ", "  ");
		}

		fprintf(stderr, "%8c", ' ');
		for (i = k; i < len; i++) {
			fprintf(stderr, "%c ",
				isalnum(buf[i] & 0xff) ? buf[i] : '.');
		}

	}

	if (label)
		fprintf(stderr, "\n--------------\n");
}

int if_openlink(const char *ifname, struct nl_sock **s, struct rtnl_link **l)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret = 0;

	sk = nl_socket_alloc();
	if (sk == NULL) {
		ret = -errno;
		return ret;
	}

	nl_connect(sk, NETLINK_ROUTE);
	link = rtnl_link_alloc();
	if (link == NULL) {
		ret = -errno;
		nl_socket_free(sk);
		return ret;
	}

	if (rtnl_link_get_kernel(sk, 0, ifname, &link) < 0) {
		ret = -1;
		goto out;
	}

	*l = link;
	*s = sk;
	return 0;

out:
	rtnl_link_put(link);
	nl_socket_free(sk);
	return ret;
}

int if_closelink(struct nl_sock *s, struct rtnl_link *l)
{
	rtnl_link_put(l);
	nl_socket_free(s);

	return 0;
}

int if_getoperstate(const char *ifname, ifopstatus_t *opstatus)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	*opstatus = rtnl_link_get_operstate(link);

	if_closelink(sk, link);

	return 0;
}

int if_setoperstate(const char *ifname, ifopstatus_t opstatus)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	uint8_t opp = 0;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	opp = rtnl_link_get_operstate(link);
	opp |= opstatus;
	rtnl_link_set_operstate(link, opp);

	if_closelink(sk, link);

	return 0;
}

int if_gethwaddr(const char *ifname, uint8_t *hwaddr)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	struct nl_addr *a;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	a = rtnl_link_get_addr(link);
	memcpy(hwaddr, nl_addr_get_binary_addr(a), nl_addr_get_len(a));

	if_closelink(sk, link);

	return 0;
}

int if_sethwaddr(const char *ifname, uint8_t *hwaddr)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	struct nl_addr *a;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	a = nl_addr_alloc(6);
	if (a) {
		ret = nl_addr_set_binary_addr(a, hwaddr, 6);
		if (!ret) {
			rtnl_link_set_addr(link, a);
		}
		nl_addr_put(a);
	}

	if_closelink(sk, link);

	return 0;
}

int if_getflags(const char *ifname, uint32_t *flags)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	*flags = rtnl_link_get_flags(link);

	if_closelink(sk, link);

	return 0;
}

int if_isloopback(const char *ifname)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	unsigned int f = 0;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	f = rtnl_link_get_flags(link);
	if_closelink(sk, link);

	return !!(f & IFF_LOOPBACK);
}

int if_setflags(const char *ifname, uint32_t flags)
{
	struct rtnl_link *link, *tmp;
	struct nl_sock *sk;
	unsigned int f = 0;
	int ret = 0;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	f = rtnl_link_get_flags(link);
	f |= flags;
	tmp = rtnl_link_alloc();
	if (tmp) {
		rtnl_link_set_flags(tmp, f);
		ret = rtnl_link_change(sk, link, tmp, 0);
		rtnl_link_put(tmp);
	}

	if_closelink(sk, link);

	return ret;
}

int if_getaddrs(const char *ifname, struct ip_address *addrs, int *num_addrs)
{
	struct rtnl_addr *naddr;
	struct nl_object *nobj;
	struct rtnl_link *link;
	struct nl_cache *res;
	struct nl_sock *sk;
	int ret = 0;
	int num;
	int i;
	int ifindex = if_nametoindex(ifname);


	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	ret = rtnl_addr_alloc_cache(sk, &res);
	if (ret)
		goto out;

	num = nl_cache_nitems(res);
	if (*num_addrs < num)
		num = *num_addrs;

	nobj = nl_cache_get_first(res);
	naddr = (struct rtnl_addr *)nobj;
	*num_addrs = 0;

	for (i = 0; i < num; i++) {
		struct nl_addr *local = rtnl_addr_get_local(naddr);
		struct ip_address *ip;
		int family;

		if (rtnl_addr_get_ifindex(naddr) == ifindex) {
			family = nl_addr_get_family(local);
			if (family == AF_INET6 || family == AF_INET) {
				ip = addrs + *num_addrs;
				ip->family = family;
				memcpy(&ip->addr,
				       nl_addr_get_binary_addr(local),
				       nl_addr_get_len(local));

				*num_addrs += 1;
			}
		}

		nobj = nl_cache_get_next(nobj);
		naddr = (struct rtnl_addr *)nobj;
	}

out:
	if_closelink(sk, link);

	return 0;
}

int if_getstats(const char *ifname, struct if_stats *s)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret;

	if (!s)
		return -1;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	s->rx_packets = rtnl_link_get_stat(link, RTNL_LINK_RX_PACKETS);
	s->tx_packets = rtnl_link_get_stat(link, RTNL_LINK_TX_PACKETS);
	s->rx_bytes = rtnl_link_get_stat(link, RTNL_LINK_RX_BYTES);
	s->tx_bytes = rtnl_link_get_stat(link, RTNL_LINK_TX_BYTES);
	s->rx_errors = rtnl_link_get_stat(link, RTNL_LINK_RX_ERRORS);
	s->tx_errors = rtnl_link_get_stat(link, RTNL_LINK_TX_ERRORS);
	s->rx_dropped = rtnl_link_get_stat(link, RTNL_LINK_RX_DROPPED);
	s->tx_dropped = rtnl_link_get_stat(link, RTNL_LINK_TX_DROPPED);
	s->rx_errors_crc = rtnl_link_get_stat(link, RTNL_LINK_RX_CRC_ERR);

	if_closelink(sk, link);

	return 0;
}

int if_isbridge(const char *ifname)
{
	DIR *dir;
	char path[512] = { 0 };

	snprintf(path, 512, "/sys/class/net/%s/bridge", ifname);
	dir = opendir(path);
	if (dir) {
		closedir(dir);
		return 1;
	}

	return 0;
}

/* Returns 0 if not; else ifindex of master interface.
 * On error, returns -1.
 */
int if_isbridge_interface(const char *ifname)
{
	struct rtnl_link *link, *mlink;
	struct nl_sock *sk;
	int ret = 0;
	int mifindex;

	ret = if_openlink(ifname, &sk, &link);
	if (ret)
		return -1;

	mifindex = rtnl_link_get_master(link);
	if (!mifindex)
		goto out;

	ret = rtnl_link_get_kernel(sk, mifindex, NULL, &mlink);
	if (ret)
		goto out;

	/* if (!strncmp(rtnl_link_get_type(mlink), "bridge", 6)) */

	ret = rtnl_link_is_bridge(mlink);
	if (ret == 1)
		ret = mifindex;

	rtnl_link_put(mlink);

out:
	if_closelink(sk, link);
	return ret;
}

int br_get_iflist(const char *brname, int *num, char ifs[][16])
{
	char path[512] = { 0 };
	struct dirent **namelist;
	int i = 0;
	int n;

	snprintf(path, 512, "/sys/class/net/%s/brif", brname);
	n = scandir(path, &namelist, NULL, alphasort);
	if (n < 0) {
		printf("scandir error\n");
		return -1;
	} else {
		printf("n = %d\n", n);
		*num = 0;
		for (i = 0; i < n; i++) {
			if (namelist[i]->d_name[0] == '.' &&
			    (namelist[i]->d_name[1] == '\0' ||
			     (namelist[i]->d_name[1] == '.' &&
			      namelist[i]->d_name[2] == '\0')))
				continue;


			printf("%s\n", namelist[i]->d_name);
			snprintf(ifs[*num], 16, "%s", namelist[i]->d_name);
			*num += 1;
			free(namelist[i]);
		}
		free(namelist);
	}

	return 0;
}

int br_add(const char *brname)
{
	struct nl_sock *sk;
	int ret = 0;

	sk = nl_socket_alloc();
	if (sk == NULL) {
		ret = -errno;
		return ret;
	}

	nl_connect(sk, NETLINK_ROUTE);
	ret = rtnl_link_bridge_add(sk, brname);
	nl_socket_free(sk);

	return ret;
}

int br_del(const char *brname)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret = 0;

	sk = nl_socket_alloc();
	if (sk == NULL) {
		ret = -errno;
		return ret;
	}

	nl_connect(sk, NETLINK_ROUTE);
	ret = rtnl_link_get_kernel(sk, 0, brname, &link);
	if (ret)
		goto out;

	rtnl_link_delete(sk, link);
out:
	nl_socket_free(sk);
	return ret;
}

int br_addif(const char *brname, const char *ifname)
{
	struct rtnl_link *brlink, *link;
	struct nl_sock *sk;
	int ret = 0;


	ret = if_openlink(brname, &sk, &brlink);
	if (ret)
		return -1;

	ret = rtnl_link_get_kernel(sk, 0, ifname, &link);
	if (ret)
		goto out;

	ret = rtnl_link_enslave(sk, brlink, link);
	if (ret)
		goto out;

	rtnl_link_put(link);

out:
	if_closelink(sk, brlink);
	return ret;
}

int br_delif(const char *brname, const char *ifname)
{
	struct rtnl_link *brlink, *link;
	struct nl_sock *sk;
	int ret = 0;


	ret = if_openlink(brname, &sk, &brlink);
	if (ret)
		return -1;

	ret = rtnl_link_get_kernel(sk, 0, ifname, &link);
	if (ret)
		goto out;

	ret = rtnl_link_release(sk, link);
	if (ret)
		goto out;

	rtnl_link_put(link);

out:
	if_closelink(sk, brlink);
	return ret;
}

int macvlan_addif(const char *ifname, const char *ifnew, uint8_t *macaddr,
		  const char *mode)
{
	struct rtnl_link *link;
	struct nl_addr* addr;
	struct nl_sock *sk;
	int mifindex;
	int ret = 0;


	if (!macaddr)
		return -1;

	sk = nl_socket_alloc();
	if (sk == NULL) {
		ret = -errno;
		return ret;
	}

	nl_connect(sk, NETLINK_ROUTE);
	mifindex = if_nametoindex(ifname);
	if (!mifindex) {
		ret = -errno;
		goto out_ret;
	}

	link = rtnl_link_macvlan_alloc();
	if (!link)
		goto out_ret;

	if (ifnew)
		rtnl_link_set_name(link, ifnew);

	rtnl_link_set_link(link, mifindex);
	addr = nl_addr_build(AF_LLC, macaddr, 6);
	rtnl_link_set_addr(link, addr);
	nl_addr_put(addr);

	ret = rtnl_link_macvlan_set_mode(link, mode == NULL ?
					rtnl_link_macvlan_str2mode("bridge") :
					rtnl_link_macvlan_str2mode(mode));

	if (ret)
		goto out;

	ret = rtnl_link_add(sk, link, NLM_F_CREATE);

out:
	rtnl_link_put(link);
out_ret:
	nl_socket_free(sk);

	return ret;
}

int macvlan_delif(const char *ifname)
{
	struct rtnl_link *link;
	struct nl_sock *sk;
	int ret = 0;

	sk = nl_socket_alloc();
	if (sk == NULL) {
		ret = -errno;
		return ret;
	}

	nl_connect(sk, NETLINK_ROUTE);
	ret = rtnl_link_get_kernel(sk, 0, ifname, &link);
	if (ret)
		goto out;

	rtnl_link_delete(sk, link);
out:
	nl_socket_free(sk);
	return ret;
}



/* This function checks only if interface is of 802.11 type.
 * By default an interface is otherwise assumed to be 802.3 ethernet.
 * TODO: for PLD, MOCA etc.
 */
int if_getmediatype(const char *ifname, enum if_mediatype *mtype)
{
	struct stat s;
	char path[512] = {0};

	*mtype = IF_MEDIA_ETH;
	memset(&s, 0, sizeof(struct stat));
	snprintf(path, 512, "/sys/class/net/%s/phy80211", ifname);
	if (lstat(path, &s) != -1) {
		if ((s.st_mode & S_IFMT) == S_IFLNK)
			*mtype = IF_MEDIA_WIFI;
	}

	return 0;
}

int test_util()
{
	ifopstatus_t op;
	char buf[128] = { 0 };
	uint8_t mac[6] = { 0 };
	char names[32][16] = {0};
	int n = 32;

	if_getoperstate("enx18d6c71f5b64", &op);

	printf("operstate: %s\n", rtnl_link_operstate2str(op, buf, 128));

	if_gethwaddr("enx18d6c71f5b64", mac);
	printf("mac: %02x:%02x:%02x:%02x:%02x:%02x\n",
			mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);


	br_get_iflist("br-lan", &n, names);

	return 0;
}
