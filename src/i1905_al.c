/*
 * i1905_al.c - IEEE-1905 AL functions
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if_arp.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <arpa/inet.h>

#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>

#include <easy/easy.h>
#include <wifi.h>

#include "debug.h"
#include "worker.h"
#include "bufutil.h"
#include "util.h"
#include "timer.h"
#include "config.h"
#include "cmdu.h"
#include "cmdu_ackq.h"
#include "cmdufrag.h"
#include "i1905_dm.h"
#include "i1905.h"


#include "1905_tlvs.h"

uint8_t wifi_rssi_to_rcpi(int rssi)
{
	if (!rssi)
		return 255;

	if (rssi < -110)
		return 0;

	if (rssi > 0)
		return 220;

	return (rssi + 110) * 2;
}



#if 0
static struct i1905_ipv4 *alloc_ipv4(void)
{
	struct i1905_ipv4 *ip;

	ip = calloc(1, sizeof(*ip));
	return ip;
}

static struct i1905_ipv6 *alloc_ipv6(void)
{
	struct i1905_ipv6 *ip;

	ip = calloc(1, sizeof(*ip));
	return ip;
}
#endif


int i1905_get_link_info(struct i1905_interface *iface, uint8_t *peer_macaddr)
{

	return 0;
}

int i1905_dm_update_interface_linkmetrics(struct i1905_private *priv,
					  struct i1905_interface *iface)
{
	struct i1905_neighbor_interface *nif;
	struct if_stats s = {0};
	int ret;


	if (!iface)
		return -1;


	if (!IS_MEDIA_WIFI(iface->media)) {
		ret = if_getstats(iface->ifname, &s);
		if (ret)
			return -1;
	}

	list_for_each_entry(nif, &iface->nbriflist, list) {
		if (!IS_MEDIA_WIFI(iface->media)) {
			nif->metric.br_present = iface->is_brif ? true : false;
			nif->metric.tx_errors = s.tx_errors;
			nif->metric.rx_errors = s.rx_errors;
			nif->metric.tx_packets = s.tx_packets;
			nif->metric.rx_packets = s.rx_packets;
			nif->metric.available = 100;
			//nif->metric.max_rate;
			//nif->metric.max_phyrate;
			nif->metric.rssi = 255;
		} else {
			struct ieee80211_info *wifi =
				(struct ieee80211_info *)iface->mediainfo;
			struct wifi_sta sta = {0};


			if (wifi->role == IEEE80211_ROLE_AP) {
				ret = wifi_get_sta_info(iface->ifname, nif->macaddr, &sta);
			} else if (wifi->role == IEEE80211_ROLE_STA) {
				ret = wifi_sta_info(iface->ifname, &sta);
			}

			if (!ret) {
				nif->metric.br_present = iface->is_brif ? true : false;
				nif->metric.tx_errors = sta.stats.tx_err_pkts;
				nif->metric.rx_errors = sta.stats.rx_fail_pkts;
				nif->metric.tx_packets = sta.stats.tx_pkts;
				nif->metric.rx_packets = sta.stats.rx_pkts;
				nif->metric.available = 100;
				nif->metric.max_rate = sta.maxrate;
				nif->metric.max_phyrate = sta.rate.rate;
				nif->metric.rssi = wifi_rssi_to_rcpi(sta.rssi[0]);
			}
		}
	}

	return 0;
}

int i1905_dm_update_interface_self(struct i1905_private *p,
				   struct i1905_interface *iface)
{
	struct ip_address ips[32] = {0};
	enum if_mediatype mtype;
	int num = 32;
	int ret;
	int ifindex;


	if (!iface)
		return -1;

	dbg("%s: %s\n", __func__, iface->ifname);

	ifindex = if_nametoindex(iface->ifname);
	if (!ifindex) {
		err("%s: %s not found\n", __func__, iface->ifname);
		return -1;
	}

	if_getflags(iface->ifname, &iface->ifstatus);
	if (!(iface->ifstatus & IFF_UP)) {
		err("%s: %s not up\n", __func__, iface->ifname);
		return 0;
	}

	if (ifindex != iface->ifindex) {
		err("%s: %s ifindex mismatch (old = %d, new = %d) rebinding\n",
			__func__, iface->ifname, iface->ifindex, ifindex);

		i1905_rebind_interface(p, iface->priv);
	}

	ret = if_isbridge_interface(iface->ifname);
	if (ret > 0) {
		iface->is_brif = true;
		iface->br_ifindex = ret;
	} else {
		iface->is_brif = false;
		iface->br_ifindex = 0;
	}


	ret = if_getaddrs(iface->ifname, ips, &num);
	if (!ret) {
		if (iface->ipaddrs) {
			free(iface->ipaddrs);
			iface->ipaddrs = NULL;
			iface->num_ipaddrs = 0;
		}

		if (num > 0) {
			iface->ipaddrs = calloc(num, sizeof(struct ip_address));
			if (!iface->ipaddrs) {
				fprintf(stderr, "-ENOMEM!\n");
				return -1;
			}

			iface->num_ipaddrs = num;
			memcpy(iface->ipaddrs, ips, num * sizeof(struct ip_address));
		}
	}

	//TODO: improve
	{
		struct neigh_queue *q = (struct neigh_queue *)&p->neigh_q;
		struct neigh_entry *e = NULL;
		int idx = 0;


		/* replace old non-1905 nbrlist */
		list_flush(&iface->non1905_nbrlist, struct i1905_non1905_neighbor, list);
		iface->num_neighbor_non1905 = 0;

		pthread_mutex_lock(&q->qlock);
		for (idx = 0; idx < NEIGH_ENTRIES_MAX; idx++) {
			hlist_for_each_entry(e, &q->table[idx], hlist) {
				if (e->is1905)
					continue;

				if (e->is1905_slave)
					continue;

				if ((iface->brport && e->brport == iface->brport) ||
				    !strncmp(e->ifname, iface->ifname, 16)) {
					struct i1905_non1905_neighbor *nnbr;

					nnbr = calloc(1, sizeof(*nnbr));
					if (nnbr) {
						memcpy(nnbr->macaddr, e->macaddr, 6);
						list_add_tail(&nnbr->list, &iface->non1905_nbrlist);
						iface->num_neighbor_non1905++;
					}
				}
			}
		}
		pthread_mutex_unlock(&q->qlock);
	}

	//fprintf(stderr, "Updating mediainfo for '%s'\n", iface->ifname);
	if_getmediatype(iface->ifname, &mtype);
	if (mtype == IF_MEDIA_WIFI) {
		struct ieee80211_info *wifi;
		enum wifi_mode mode;
		uint32_t channel;
		uint8_t band = 5;
		enum wifi_bw bw;
		uint8_t s = 0;


		if (iface->mediainfo) {
			free(iface->mediainfo);
			iface->mediainfo = NULL;
			iface->media = I1905_MEDIA_UNKNOWN;
		}

		iface->mediainfo = calloc(1, sizeof(struct ieee80211_info));
		if (!iface->mediainfo) {
			fprintf(stderr, "-ENOMEM\n");
			return -1;
		}

		wifi = (struct ieee80211_info *)iface->mediainfo;

		ret = wifi_get_channel(iface->ifname, &channel, &bw);
		if (!ret) {
			wifi->ap_channel_seg0_idx = channel;
			if (channel > 0 && channel <= 14)
				band = 2;
			else if (channel >= 36 && channel < 200)
				band = 5;
		}

		/* get standard */
		ret = wifi_get_oper_stds(iface->ifname, &s);
		if (!ret) {
			if (!!(s & WIFI_AX)) {
				iface->media = band == 2 ?
						I1905_802_11AX_2_4_GHZ :
						I1905_802_11AX_5_GHZ;
			} else if (!!(s & WIFI_AC)) {
				iface->media = I1905_802_11AC_5_GHZ;
			} else if (!!(s & WIFI_N)) {
				iface->media = band == 2 ?
						I1905_802_11N_2_4_GHZ :
						I1905_802_11N_5_GHZ;
			} else if (!!(s & WIFI_A)) {
				iface->media = I1905_802_11AC_5_GHZ;
			} else if (!!(s & WIFI_G)) {
				iface->media = I1905_802_11G_2_4_GHZ;
			} else {
				iface->media = I1905_802_11B_2_4_GHZ;
			}
		}

		/* get bssid */
		ret = wifi_get_bssid(iface->ifname, wifi->bssid);
		if (ret)
			fprintf(stderr, "error wifi_get_bssid()\n");

		/* get role/mode */
		ret = wifi_get_mode(iface->ifname, &mode);
		if (!ret) {
			if (mode == WIFI_MODE_AP || mode == WIFI_MODE_AP_VLAN)
				wifi->role = IEEE80211_ROLE_AP;
			else if (mode == WIFI_MODE_STA)
				wifi->role = IEEE80211_ROLE_STA;
			else
				wifi->role = IEEE80211_ROLE_UNKNOWN;
		}

		/* get ap bandwidth */
		ret = wifi_get_bandwidth(iface->ifname, &bw);
		if (!ret) {
			switch (bw) {
			case BW20:
				wifi->ap_bandwidth = 20;
				break;
			case BW40:
				wifi->ap_bandwidth = 40;
				break;
			case BW80:
				wifi->ap_bandwidth = 80;
				break;
			case BW160:
			case BW8080:
				wifi->ap_bandwidth = 160;
				break;
			default:
				break;
			}
		}

		/* get channel seg0, seg1 */
		if (bw == BW8080) {
			//TODO
		}
	} else {

		if (iface->mediainfo) {
			free(iface->mediainfo);
			iface->mediainfo = NULL;
			iface->media = I1905_MEDIA_UNKNOWN;
		}

		iface->media = MEDIA_TYPE_IEEE_802_3AB_GIGABIT_ETHERNET;	//FIXME
		iface->mediainfo = NULL;
	}

	i1905_dm_update_interface_linkmetrics(p, iface);


	return 0;
}

int i1905_dm_update_master_interfaces(struct i1905_private *p)
{
	struct i1905_master_interface *m, *tmp;
	struct ip_address ips[32] = {0};
	int num = 32;
	int ifindex;
	int ret;

	list_for_each_entry_safe(m, tmp, &p->dm.self.miflist, list) {
		ifindex = if_nametoindex(m->ifname);
		if (!ifindex) {
			err("%s: %s vanished!\n", __func__, m->ifname);
			continue;
		}

		m->ifindex = ifindex;
		if_getflags(m->ifname, &m->ifstatus);
		if (!(m->ifstatus & IFF_UP)) {
			dbg("%s: %s not up\n", __func__, m->ifname);
			continue;
		}

		dbg("%s: %s\n", __func__, m->ifname);
		ret = if_getaddrs(m->ifname, ips, &num);
		if (!ret) {
			if (m->num_ipaddrs > 0) {
				free(m->ipaddrs);
				m->num_ipaddrs = 0;
			}

			if (num > 0) {
				m->ipaddrs = calloc(num, sizeof(struct ip_address));
				if (m->ipaddrs) {
					m->num_ipaddrs = num;
					memcpy(m->ipaddrs, ips, num * sizeof(struct ip_address));
				} else {
					dbg("%s: -ENOMEM!\n", __func__);
				}
			}
		}
	}

	return 0;
}

int i1905_dm_refresh_self(struct i1905_private *p)
{
	struct i1905_interface *iface, *tmp;
	int ifindex;
	int ret;


	list_for_each_entry_safe(iface, tmp, &p->dm.self.iflist, list) {
		ifindex = if_nametoindex(iface->ifname);
		if (!ifindex) {
			err("%s: %s vanished! Removing object....\n", __func__, iface->ifname);
			ret = i1905_remove_interface_object(p, iface->ifname);

			i1905_teardown_interface(p, iface->ifname);
			err("%s: %s\n", __func__, !ret ? "SUCCESS" : "FAILED");
			continue;
		}

		i1905_dm_update_interface_self(p, iface);
	}

	i1905_dm_update_master_interfaces(p);


	return 0;
}

