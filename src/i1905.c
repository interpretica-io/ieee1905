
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

#include "worker.h"
#include "bufutil.h"
#include "util.h"
#include "timer.h"
#include "config.h"
#include "cmdu.h"
#include "cmdu_ackq.h"
#include "i1905_dm.h"
#include "i1905.h"
#include "i1905_extension.h"


// TODO: combine following headers into one
#include "1905_tlvs.h"
#include "lldp_tlvs.h"



uint8_t MCAST_1905[] = "\x01\x80\xC2\x00\x00\x13";
uint8_t MCAST_LLDP[] = "\x01\x80\xC2\x00\x00\x0E";


const char *cmdu_type2str(uint16_t type)
{

#define T2STR(t)	case CMDU_TYPE_ ## t: return #t;

	switch (type) {
	T2STR(TOPOLOGY_DISCOVERY)
	T2STR(TOPOLOGY_NOTIFICATION)
	T2STR(TOPOLOGY_QUERY)
	T2STR(TOPOLOGY_RESPONSE)
	T2STR(VENDOR_SPECIFIC)
	T2STR(LINK_METRIC_QUERY)
	T2STR(LINK_METRIC_RESPONSE)
	T2STR(AP_AUTOCONFIGURATION_SEARCH)
	T2STR(AP_AUTOCONFIGURATION_RESPONSE)
	T2STR(AP_AUTOCONFIGURATION_WSC)
	T2STR(AP_AUTOCONFIGURATION_RENEW)
	T2STR(PUSH_BUTTON_EVENT_NOTIFICATION)
	T2STR(PUSH_BUTTON_JOIN_NOTIFICATION)
	T2STR(HIGHER_LAYER_QUERY)
	T2STR(HIGHER_LAYER_RESPONSE)
	T2STR(INTERFACE_POWER_CHANGE_REQUEST)
	T2STR(INTERFACE_POWER_CHANGE_RESPONSE)
	T2STR(GENERIC_PHY_QUERY)
	T2STR(GENERIC_PHY_RESPONSE)
	}

	return "UNKNOWN";

#undef T2STR
}


static struct i1905_extmodule *i1905_lookup_extension(struct i1905_private *p,
						      const char *name)
{
	struct i1905_extmodule *m;

	list_for_each_entry(m, &p->extlist, list) {
		if (!strncmp(m->name, name, strlen(m->name)))
			return m;
	}

	return NULL;
}

static void i1905_load_extensions(struct i1905_private *p)
{
	struct i1905_extension_config *e;


	list_for_each_entry(e, &p->cfg.extlist, list) {
		struct i1905_extmodule *mod = NULL;

		if (i1905_lookup_extension(p, e->name))
			continue;

		fprintf(stderr, "load extension '%s'\n", e->name);
		mod = i1905_load_extmodule(p, e->name);
		if (mod)
			list_add_tail(&mod->list, &p->extlist);
	}
}

int i1905_extension_register(struct i1905_private *p, char *name)
{
	struct i1905_extmodule *m;


	if (i1905_lookup_extension(p, name)) {
		fprintf(stderr, "extension '%s' already registered\n", name);
		return 0;
	}

	m = i1905_load_extmodule(p, name);
	if (m) {
		list_add_tail(&m->list, &p->extlist);
		return 0;
	}

	return -1;
}

int i1905_extension_unregister(struct i1905_private *p, char *name)
{
	struct i1905_extmodule *m;


	m = i1905_lookup_extension(p, name);
	if (!m)
		return -1;

	if (!m->paused && m->stop) {
		m->stop(m->priv);
		m->paused = 1;
	}

	return i1905_unload_extmodule(m);
}

int i1905_extension_start(struct i1905_private *p, char *name)
{
	struct i1905_extmodule *m;


	m = i1905_lookup_extension(p, name);
	if (!m)
		return -1;


	if (m->paused && m->start) {
		m->paused = 0;
		return m->start(m->priv);
	}

	return 0;
}

int i1905_extension_stop(struct i1905_private *p, char *name)
{
	struct i1905_extmodule *m;


	m = i1905_lookup_extension(p, name);
	if (!m)
		return -1;

	if (!m->paused && m->stop) {
		m->stop(m->priv);
		m->paused = 1;
	}

	return 0;
}

int i1905_start(struct i1905_private *p)
{
	fprintf(stderr, "TODO\n");
	return 0;
}

int i1905_stop(struct i1905_private *p)
{
	fprintf(stderr, "TODO\n");
	return 0;
}

int i1905_cmdu_rxq_handler(void *data)
{
	struct i1905_private *p = (struct i1905_private *)data;
	struct cmdu_buff *rxf;
	int ret;

	while (1) {
		rxf = cmdu_dequeue(&p->rxqueue);
		ret = i1905_process_cmdu(p, rxf);
	}

	return ret;
}

static struct i1905_interface *i1905_alloc_interface(const char *ifname,
						     int sizeof_ifpriv)
{
	struct i1905_interface *n = NULL;
	enum if_mediatype mtype;

	n = calloc(1, sizeof(struct i1905_interface) + sizeof_ifpriv);
	if (!n)
		return NULL;

	snprintf(n->ifname, 16, "%s", ifname);
	n->ifindex = if_nametoindex(ifname);
	if_gethwaddr(ifname, n->macaddr);
	if_getflags(ifname, &n->ifstatus);
	if_getmediatype(ifname, &mtype);		//TODO: move to init
	if (mtype == IF_MEDIA_WIFI) {
		struct ieee80211_info *wifi;
		enum wifi_mode mode;
		enum wifi_bw bw;
		uint8_t s = 0;
		int ret;

		fprintf(stderr, "%s: is WiFi ", ifname);

		n->mediainfo = calloc(1, sizeof(struct ieee80211_info));
		if (!n->mediainfo) {
			fprintf(stderr, "-ENOMEM\n");
			free(n);
			return NULL;
		}
		n->media = I1905_MEDIA_UNKNOWN;

		wifi = (struct ieee80211_info *)n->mediainfo;

		/* get standard */
		ret = wifi_get_oper_stds(ifname, &s);
		if (!ret) {
			if (!!(s & WIFI_AX)) {
				n->media = I1905_802_11AX;
				fprintf(stderr, "802.11ax\n");
			} else if (!!(s & WIFI_AC)) {
				n->media = I1905_802_11AC_5_GHZ;
				fprintf(stderr, "802.11ac\n");
			} else if (!!(s & WIFI_N)) {
				n->media = I1905_802_11N_5_GHZ;	//FIXME: 2.4
				fprintf(stderr, "802.11n\n");
			} else if (!!(s & WIFI_A)) {
				n->media = I1905_802_11AC_5_GHZ;
				fprintf(stderr, "802.11a\n");
			} else if (!!(s & WIFI_G)) {
				n->media = I1905_802_11G_2_4_GHZ;
				fprintf(stderr, "802.11g\n");
			} else {
				n->media = I1905_802_11B_2_4_GHZ;
				fprintf(stderr, "802.11b\n");
			}
		}

		/* get bssid */
		ret = wifi_get_bssid(ifname, wifi->bssid);
		if (ret)
			fprintf(stderr, "error wifi_get_bssid()\n");

		/* get role/mode */
		ret = wifi_get_mode(ifname, &mode);
		if (!ret) {
			if (mode == WIFI_MODE_AP || mode == WIFI_MODE_AP_VLAN)
				wifi->role = IEEE80211_ROLE_AP;
			else if (mode == WIFI_MODE_STA)
				wifi->role = IEEE80211_ROLE_STA;
			else
				wifi->role = IEEE80211_ROLE_UNKNOWN;
		}

		/* get ap bandwidth */
		ret = wifi_get_bandwidth(ifname, &bw);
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
		uint32_t channel;

		ret = wifi_get_channel(ifname, &channel, &bw);
		if (!ret) {
			//TODO:
			if (n->media == I1905_MEDIA_UNKNOWN)
				n->media = channel < 14 ? I1905_802_11G_2_4_GHZ : I1905_802_11AC_5_GHZ;	//FIXME
		}
		/* get channel seg0, seg1 */
		if (bw == BW8080) {
			//TODO
		}
	} else {
		fprintf(stderr, "%s: is Ethernet\n", ifname);
		n->media = MEDIA_TYPE_IEEE_802_3AB_GIGABIT_ETHERNET;	//FIXME
		n->mediainfo = NULL;
		n->authenticated = true;
	}

	n->allow_ifpower = true;
	n->power = I1905_IFPOWER_ON;			// FIXME

	//n->genphy.	// TODO

	INIT_LIST_HEAD(&n->vendorlist);
	INIT_LIST_HEAD(&n->nbriflist);		/* interface.link[] */
	INIT_LIST_HEAD(&n->non1905_nbrlist);
	//INIT_LIST_HEAD(&n->iflinklist);	/* list of 1905 nbr devices */

	n->priv = (void *)(n + 1);

	return n;
}

static void i1905_free_interface(struct i1905_interface *iface)
{
	if (iface) {
		//i1905_free_interface_neighbors	// TODO
		//i1905_free_interface_links
		//i1905_free_interface_vendors
		free(iface);
	}
}

struct i1905_interface *i1905_ifname_to_interface(struct i1905_private *priv,
						  const char *ifname)
{
	struct i1905_interface *ifs;
	struct i1905_selfdevice *self;


	self = &priv->dm.self;

	list_for_each_entry(ifs, &self->iflist, list) {
		if (!strncmp(ifs->ifname, ifname, 16))
			return ifs;
	}

	return NULL;
}

int i1905_send_cmdu(struct i1905_interface_private *ifpriv,
		    uint8_t *dst, uint8_t *src, uint16_t ethtype,
		    struct cmdu_buff *frm)
{
	struct i1905_interface *iface = i1905_interface_priv(ifpriv);
	struct ether_header *eh;
	struct sockaddr_ll sa;
	int ret;


	/* TODO: if data = NULL or datalen = 0, assume 1905 ACK */

	if (!frm)
		return -1;

	if (frm->cdata && frm->cdata->hdr.mid == 0)
		frm->cdata->hdr.mid = cmdu_get_next_mid();


	/* copy ethhdr + vlan tag? */
	frm->head += 4;		// TODO: vlan

	eh = (struct ether_header *)frm->head;
	frm->len = frm->datalen + sizeof(struct ether_header) + sizeof(struct cmdu_header);
	if (hwaddr_is_zero(src))
		memcpy(eh->ether_shost, iface->macaddr, 6);
	else
		memcpy(eh->ether_shost, src, 6);


	if (hwaddr_is_zero(dst))
		memcpy(eh->ether_dhost, iface->aladdr, 6);
	else
		memcpy(eh->ether_dhost, dst, 6);

	eh->ether_type = htons(ethtype);
	sa.sll_ifindex = iface->ifindex;
	sa.sll_halen = ETH_ALEN;
	memcpy(sa.sll_addr, dst, 6);

	//bufprintf(frm->head, frm->len, "i1905_send_cmdu");

	ret = sendto(ifpriv->sock_1905, frm->head, frm->len, 0, (struct sockaddr*)&sa,
		     sizeof(struct sockaddr_ll));
	if (ret < 0) {
		printf("%s: failed to send!!!!!!!\n", __func__);
		return -1;
	}

	return 0;
}

int i1905_send_cmdu_relay_mcast(struct i1905_private *priv, const char *ifname,
				uint8_t *dst, uint8_t *src, uint16_t ethtype,
				struct cmdu_buff *frm)
{
	struct i1905_selfdevice *self;
	struct i1905_interface *ifs;
	struct ether_header *eh;
	struct sockaddr_ll sa;
	int ret;



	if (!priv || !frm || !frm->cdata)
		return -1;


	if (!IS_CMDU_RELAY_MCAST(frm->cdata))
		return -1;


	self = &priv->dm.self;

	if (frm->cdata && frm->cdata->hdr.mid == 0)
		frm->cdata->hdr.mid = cmdu_get_next_mid();



	/* copy ethhdr + vlan tag? */
	frm->head += 4;		// TODO: vlan

	eh = (struct ether_header *)frm->head;
	frm->len = frm->datalen + sizeof(struct ether_header) +
						sizeof(struct cmdu_header);


	list_for_each_entry(ifs, &self->iflist, list) {
		struct i1905_interface_private *ifpriv = ifs->priv;

		/* skip sending out of the receiving interface */
		if (ifname && !strncmp(ifname, ifs->ifname, 16))
			continue;

		if (hwaddr_is_zero(src))
			memcpy(eh->ether_shost, ifs->macaddr, 6);
		else
			memcpy(eh->ether_shost, src, 6);


		if (hwaddr_is_zero(dst))
			memcpy(eh->ether_dhost, ifs->aladdr, 6);
		else
			memcpy(eh->ether_dhost, dst, 6);

		eh->ether_type = htons(ethtype);
		sa.sll_ifindex = ifs->ifindex;
		sa.sll_halen = ETH_ALEN;
		memcpy(sa.sll_addr, dst, 6);

		ret = sendto(ifpriv->sock_1905, frm->head, frm->len, 0,
			     (struct sockaddr*)&sa, sizeof(struct sockaddr_ll));
		if (ret < 0) {
			fprintf(stderr, "Error sending relay mcast through '%s'\n",
				ifs->ifname);
		}
	}

	return 0;
}

int i1905_cmdu_tx(struct i1905_interface_private *ifpriv,
		  uint8_t *dst, uint8_t *src, uint16_t type, uint16_t *mid,
		  uint8_t *data, int datalen)
{
	struct cmdu_buff *frm = NULL;
	struct i1905_private *priv;
	uint16_t resp_type;
	int ret = 0;


	if (!data && is_cmdu_tlv_required(type)) {
		fprintf(stderr, "%s: Invalid cmdu. %s requires tlv data\n",
			__func__, cmdu_type2str(type));
		return -1;
	}


	frm = cmdu_alloc_default();
	if (!frm) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	frm->cdata = (struct cmdu_linear *)(frm->head + 18);
	cmdu_set_type(frm, type);

	if (*mid == 0)
		*mid = cmdu_get_next_mid();

	cmdu_set_mid(frm, *mid);
	CMDU_SET_LAST_FRAGMENT(frm->cdata);

	frm->data = (uint8_t *)(frm->cdata + 1);
	frm->tail = frm->data;


	if (data)
		ret = cmdu_put(frm, data, datalen);


#if 0	// TODO: extension handling
	if (ifpriv) {
		int res;

		priv = (struct i1905_private *)ifpriv->i1905private;

		// TODO: hook macro for extensions
		res = extmodule_maybe_process_cmdu(&priv->extlist, frm);
		switch (res) {
		case CMDU_NOK:
			break;
		case CMDU_DROP:
			break;
		case CMDU_OK:
			fprintf(stderr, "Extension return OK\n");
			break;
		case CMDU_SKIP:
			break;
		default:
			break;
		}
	}
#endif

	if (!ret)
		ret = cmdu_put_eom(frm);

	if (ret) {
		cmdu_free(frm);
		return ret;
	}

	ret = i1905_send_cmdu(ifpriv, dst, src, ETHERTYPE_1905, frm);
	if (ret < 0) {
		fprintf(stderr, "%s: failed!!!!!!!\n", __func__);
		goto out;
	}

	resp_type = cmdu_expect_response(type);
	if (resp_type != CMDU_TYPE_NONE) {
		priv = (struct i1905_private *)ifpriv->i1905private;
		cmdu_ackq_enqueue(&priv->txack_q, resp_type, *mid, dst,
				  CMDU_DEFAULT_TIMEOUT, NULL);
	}

out:
	cmdu_free(frm);
	return ret;
}


static void i1905_recv_1905(struct uloop_fd *fd, unsigned int events)
{
	struct i1905_interface_private *ifpriv =
		container_of(fd, struct i1905_interface_private, uloop_1905);
	struct i1905_interface *iface = i1905_interface_priv(ifpriv);
	struct i1905_private *priv = (struct i1905_private *)ifpriv->i1905private;
	int res;


	for (;;) {
		struct cmdu_buff *rxf = NULL;
		int eth_hdrsize = 14;


		rxf = cmdu_alloc_default();
		if (!rxf) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return;
		}

		res = recvfrom(ifpriv->sock_1905, rxf->head, 1518,
			       0, NULL, NULL);
		if (res == -1) {
			//fprintf(stderr, "1905 recv error\n");
			break;
		}

		fprintf(stderr, "%s: Rx 1905 CMDU ifname = %s\n", __func__, iface->ifname);
		bufprintf(rxf->head, res, "Received 1905 CMDU");

		if (*(rxf->head + 12) == 0x81 && *(rxf->head + 13) == 0x00) {
			/* vlan tagged */
			eth_hdrsize += 4;
		}
		rxf->len = res;
		rxf->cdata = (struct cmdu_linear *)(rxf->head + eth_hdrsize);
		rxf->data = (uint8_t *)(rxf->cdata + 1);
		rxf->datalen = res - eth_hdrsize - sizeof(struct cmdu_header);
		rxf->tail = rxf->data + rxf->datalen;
		memcpy(rxf->dev_macaddr, iface->macaddr, 6);
		strncpy(rxf->dev_ifname, iface->ifname, 15);
		memcpy(rxf->origin, rxf->head + 6, 6);

		if (!IS_CMDU_LAST_FRAGMENT(rxf->cdata)) {
			cmdufrag_queue_enqueue(&ifpriv->rxfrag_queue, rxf,
						CMDU_DEFAULT_TIMEOUT);
		} else {
			if (rxf->cdata->hdr.fid == 0) {
				cmdu_enqueue(&priv->rxqueue, rxf);
			} else {
				struct cmdu_buff *rxff;

				cmdufrag_queue_enqueue(&ifpriv->rxfrag_queue,
						       rxf, CMDU_DEFAULT_TIMEOUT);
				rxff = cmdu_defrag(&ifpriv->rxfrag_queue, rxf);
				if (rxff)
					cmdu_enqueue(&priv->rxqueue, rxf);
			}

			cmdu_queue_signal(&priv->rxqueue);
		}
	}
}

static int i1905_init_interface_socket_1905(struct i1905_interface *n,
					    struct i1905_interface_private *priv)
{
	unsigned int ifindex = 0;
	struct sockaddr_ll sa;
	struct packet_mreq mr;
	int reuse = 1;
	int flags;
	int ret;
	int sk;


	sk = socket(AF_PACKET, SOCK_RAW, htons(ETHERTYPE_1905));
	if (sk < 0) {
		fprintf(stderr, "packet socket err\n");
		return -1;
	}

	flags = fcntl(sk, F_GETFL, 0);
	if (flags != -1) {
		fcntl(sk, F_SETFL, flags | O_NONBLOCK);
	}

	if (setsockopt(sk, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0) {
		fprintf(stderr, "reuseaddr err\n");
		close(sk);
		return -1;
	}

	ifindex = if_nametoindex(n->ifname);
	/* fprintf(stderr, "%s: ifname = %s ifindex = %d\n", __func__, n->ifname, ifindex); */
	sa.sll_family = PF_PACKET;
	sa.sll_protocol = htons(ETHERTYPE_1905);
	sa.sll_halen = ETH_ALEN;
	sa.sll_ifindex = ifindex;
	if ((bind(sk, (struct sockaddr *)&sa, sizeof(struct sockaddr_ll))) != 0) {
		fprintf(stderr, "bind() error\n");
		close(sk);
		return -1;
	}

	/* subscribe to 1905 multicast */
	memset(&mr,0,sizeof(mr));
	mr.mr_ifindex = sa.sll_ifindex;
	mr.mr_type = PACKET_MR_MULTICAST;
	mr.mr_alen = 6;
	memcpy(mr.mr_address, "\x01\x80\xC2\x00\x00\x13", 6);
	if (setsockopt(sk, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &mr, sizeof(mr)) < 0) {
		fprintf(stderr, "%s: setsockopt error (%s)\n", __func__,
			strerror(errno));
		close(sk);
		return -1;
	}


	priv->sock_1905 = sk;
	priv->uloop_1905.fd = sk;
	priv->uloop_1905.cb = i1905_recv_1905;
	ret = uloop_fd_add(&priv->uloop_1905, ULOOP_READ | ULOOP_EDGE_TRIGGER);
	if (ret) {
		close(sk);
		priv->sock_1905 = -1;
		return -1;
	}

	return 0;
}

static void i1905_recv_lldp(struct uloop_fd *fd, unsigned int events)
{
	int res;
	struct i1905_interface_private *ifpriv =
		container_of(fd, struct i1905_interface_private, uloop_lldp);
	struct i1905_interface *iface = i1905_interface_priv(ifpriv);
	struct i1905_private *priv = (struct i1905_private *)ifpriv->i1905private;



	for (;;) {
		struct cmdu_buff *rxf = NULL;
		int eth_hdrsize = 14;


		rxf = cmdu_alloc_default();
		if (!rxf) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return;
		}


		res = recvfrom(ifpriv->sock_lldp, rxf->head, 1518,
				0, NULL, NULL);
		if (res == -1) {
			//fprintf(stderr, "lldp recv error\n");
			break;
		}

		bufprintf(rxf->head, res, "Received lldp data");

		if (*(rxf->head + 12) == 0x81 && *(rxf->head + 13) == 0x00) {
			/* vlan tagged */
			eth_hdrsize += 4;
		}
		rxf->len = res;
		rxf->data = rxf->head + eth_hdrsize;
		rxf->cdata = NULL;
		rxf->datalen = res - eth_hdrsize;
		rxf->tail = rxf->data + rxf->datalen;
		memcpy(rxf->dev_macaddr, iface->macaddr, 6);
		strncpy(rxf->dev_ifname, iface->ifname, 15);
		memcpy(rxf->origin, rxf->head + 6, 6);

		cmdu_enqueue(&priv->rxqueue, rxf);
		cmdu_queue_signal(&priv->rxqueue);
	}
}

static int i1905_init_interface_socket_lldp(struct i1905_interface *n,
					    struct i1905_interface_private *priv)
{
	unsigned int ifindex = 0;
	struct sockaddr_ll sa;
	struct packet_mreq mr;
	int reuse = 1;
	int flags;
	int ret;
	int sk;


	sk = socket(AF_PACKET, SOCK_RAW, htons(ETHERTYPE_LLDP));
	if (sk < 0) {
		fprintf(stderr, "socket err\n");
		return -1;
	}

#if 0
	flags = fcntl(sk, F_GETFL, 0);
	if (flags != -1) {
		fcntl(sk, F_SETFL, flags | O_NONBLOCK);
	}
#endif

	if (setsockopt(sk, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0) {
		fprintf(stderr, "reuseaddr err\n");
		close(sk);
		return -1;
	}

	ifindex = if_nametoindex(n->ifname);
	/* fprintf(stderr, "%s: ifname = %s ifindex = %d\n", __func__, n->ifname, ifindex); */
	sa.sll_family = PF_PACKET;
	sa.sll_protocol = htons(ETHERTYPE_LLDP);
	sa.sll_halen = ETH_ALEN;
	sa.sll_ifindex = ifindex;
	if ((bind(sk, (struct sockaddr *)&sa, sizeof(struct sockaddr_ll))) != 0) {
		fprintf(stderr, "bind() error\n");
		close(sk);
		return -1;
	}

	/* subscribe to lldp multicast */
	memset(&mr,0,sizeof(mr));
	mr.mr_ifindex = sa.sll_ifindex;
	mr.mr_type = PACKET_MR_MULTICAST;
	mr.mr_alen = ETH_ALEN;
	memcpy(mr.mr_address, "\x01\x80\xC2\x00\x00\x0E", ETH_ALEN);
	if (setsockopt(sk, SOL_PACKET, PACKET_ADD_MEMBERSHIP, &mr, sizeof(mr)) < 0) {
		fprintf(stderr, "%s: setsockopt error (%s)\n", __func__,
			strerror(errno));
		close(sk);
		return -1;
	}


	priv->sock_lldp = sk;
	priv->uloop_lldp.fd = sk;
	priv->uloop_lldp.cb = i1905_recv_lldp;
	ret = uloop_fd_add(&priv->uloop_lldp, ULOOP_READ | ULOOP_EDGE_TRIGGER);
	if (ret) {
		close(sk);
		priv->sock_lldp = -1;
		return -1;
	}

	return 0;
}

static int i1905_create_al_interface(struct i1905_private *p)
{
	//TODO

	return 0;
}

static int i1905_destroy_al_interface(struct i1905_private *p)
{
	//TODO

	return 0;
}

static int i1905_init_interface_private_wsc(struct i1905_interface *n)
{
	struct i1905_interface_private *p =
			(struct i1905_interface_private *)n->priv;
	struct i1905_interface_private_wsc *wsc;
	struct i1905_private *priv= (struct i1905_private *)p->i1905private;

	uint32_t channel;
	enum wifi_bw bw;
	int ret;


	wsc = calloc(1, sizeof(*wsc));
	if (!wsc) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -ENOMEM;
	}

	p->wsc = wsc;

	//TODO: get real data -
	// auth_type, enc_type

	//wifi_get_wps_device_info(n->ifname, struct wps_device *info)

	//XXX: get this through n->media
	ret = wifi_get_channel(n->ifname, &channel, &bw);
	if (!ret) {
		p->wsc->band = (channel > 0 && channel < 14) ?
						WPS_RF_24GHZ : WPS_RF_50GHZ;
	}


	snprintf(wsc->manufacturer, 64, "Unknown");
	snprintf(wsc->device_name, 32, "Unknown");
	snprintf(wsc->model_name, 32, "Unknown");
	wsc->os_version = 0x00000001;

#if 0
	if (IS_MEDIA_WIFI_2GHZ(n->media)) {
		p->wsc->band = WPS_RF_24GHZ;

		if (!!(priv->cfg.registrar & I1905_CONFIG_REGISTRAR_2G))
			p->registrar = true;
	}

	if (IS_MEDIA_WIFI_5GHZ(n->media) || n->media == I1905_802_11AX) {
		p->wsc->band |= WPS_RF_50GHZ;

		if (!!(priv->cfg.registrar & I1905_CONFIG_REGISTRAR_5G))
			p->registrar = true;
	}
#endif

	// TODO: get 'enum wps_state' and decide
	p->configured = false;
	fprintf(stderr, "[%s]   WSC band = %d\n", n->ifname, p->wsc->band);

	return 0;
}

static int i1905_setup_interface_priv(struct i1905_interface *n)
{
	struct i1905_interface_private *p =
			(struct i1905_interface_private *)n->priv;


	p->iface = n;
	p->sock_1905 = -1;
	p->sock_lldp = -1;

	cmdufrag_queue_init(&p->rxfrag_queue);

	if (IS_MEDIA_WIFI(n->media))
		i1905_init_interface_private_wsc(n);

	i1905_init_interface_socket_1905(n, p);
	i1905_init_interface_socket_lldp(n, p);

	return 0;
}

static int i1905_init_interface(struct i1905_interface *n,
				int (*setup_priv)(struct i1905_interface *n))
{
	int ret = 0;

	if (setup_priv)
		ret = setup_priv(n);

	return ret;
}

struct i1905_interface *i1905_lookup_interface(struct i1905_private *p,
					       char *ifname)
{
	struct i1905_interface *iface = NULL;


	list_for_each_entry(iface, &p->dm.self.iflist, list) {
		if (!strncmp(iface->ifname, ifname, 15))
			return iface;
	}

	return NULL;
}

static int i1905_init_interfaces(struct i1905_private *p)
{
	struct i1905_config *cfg = &p->cfg;
	struct i1905_iface_config *f;

	list_for_each_entry(f, &cfg->iflist, list) {
		struct i1905_interface *iface;


		fprintf(stderr, "%s: ifname = %s\n", __func__, f->ifname);

		if (f->is_bridge && if_isbridge(f->ifname)) {
			char cmd[512] = {0};
			char ifnames[32][16] = {0};
			int n = 32;
			int ret;
			int i;

			fprintf(stderr, "%s: %s is bridge\n", __func__, f->ifname);
			ret = br_get_iflist(f->ifname, &n, ifnames);
			if (ret)
				return -1;

			for (i = 0; i < n; i++) {
				iface = i1905_alloc_interface(ifnames[i],
						sizeof(struct i1905_interface_private));


				//TODO: improve following assignment
				((struct i1905_interface_private *)iface->priv)->i1905private = p;

				i1905_init_interface(iface, i1905_setup_interface_priv);
				iface->device = &p->dm.self;
				iface->is_brif = true;
				iface->brport = 0xffffffff;	//TODO
				memcpy(iface->aladdr, cfg->macaddr, 6);
				/* fprintf(stderr, "%s: aladdr = " MACFMT "\n",
					__func__, MAC2STR(cfg->macaddr)); */


				list_add_tail(&iface->list, &p->dm.self.iflist);
				p->dm.self.num_interface++;

				fprintf(stderr, "bypass bridge flow for unicast CMDUs to " MACFMT "\n",
					MAC2STR(iface->macaddr));
				snprintf(cmd, 511,
					"ebtables -t broute -I BROUTING 1 -d " MACFMT " -p 0x893a -j DROP",
					MAC2STR(iface->macaddr));
				system(cmd);
			}

			fprintf(stderr, "bypass bridge flow for CMDUs to our AL-address\n");
			snprintf(cmd, 511,
				"ebtables -t broute -I BROUTING 1 -d " MACFMT " -p 0x893a -j DROP",
				MAC2STR(cfg->macaddr));
			system(cmd);


			fprintf(stderr, "bypass bridge flow for multicast CMDUs\n");
			snprintf(cmd, 511,
				"ebtables -t broute -I BROUTING 1 -d " MACFMT " -p 0x893a -j DROP",
				MAC2STR(MCAST_1905));
			system(cmd);

		} else {
			/* config cannot be trusted; ensure that ifname is not added
			 * more than ones.
			 */
			if (i1905_lookup_interface(p, f->ifname) != NULL)
				continue;

			iface = i1905_alloc_interface(f->ifname,
					sizeof(struct i1905_interface_private));
			if (iface) {
				i1905_init_interface(iface, i1905_setup_interface_priv);
				iface->device = &p->dm.self;
				iface->is_brif = false;
				iface->brport = 0xffffffff;
				memcpy(iface->aladdr, cfg->macaddr, 6);
				((struct i1905_interface_private *)iface->priv)->i1905private = p;
				fprintf(stderr, "%s: aladdr = " MACFMT "\n",
					__func__, MAC2STR(cfg->macaddr));

				list_add_tail(&iface->list, &p->dm.self.iflist);
				p->dm.self.num_interface++;

				if (!p->al_ifindex) {
					int res;

					res = macvlan_addif(f->ifname,
							    p->al_ifname,
							    cfg->macaddr,
							    NULL);
					if (!res) {
						p->al_ifindex = if_nametoindex(p->al_ifname);
						fprintf(stderr, "Bringing up AL interface ifindex = %d\n",
							p->al_ifindex);
						res = if_setflags(p->al_ifname, IFF_UP);
						if (res) {
							fprintf(stderr, "Failed to bring up al-interface!!!!!\n");
						}
					}
				}
			}
		}
	}

	return 0;
}

static void i1905_periodic_refresh_self(atimer_t *t)
{
	struct i1905_private *p = container_of(t, struct i1905_private, refreshtimer);

	i1905_dm_refresh_self(p);

	timer_set(t, 5000);
}

static int i1905_init_al(struct i1905_private *p)
{
	int ret;

	i1905_dm_init(&p->dm, &p->cfg);

	cmdu_queue_init(&p->rxqueue);
	cmdu_ackq_init(&p->txack_q);

	fprintf(stderr, "%s: starting rx worker...\n", __func__);
	p->rxwork.data = p;
	p->rxwork.func = i1905_cmdu_rxq_handler;
	worker_init(&p->rxwork);


	ret = i1905_init_interfaces(p);
	if (ret)
		return -1;

	i1905_periodic_refresh_self(&p->refreshtimer);

	return 0;
}

void heartbeat_timer_cb(atimer_t *t)
{
	struct i1905_private *p = container_of(t, struct i1905_private, hbtimer);

	UNUSED(p);

	timer_set(t, 1000);
}

int i1905_run_bridge_discovery(struct i1905_private *p)
{
	struct i1905_interface *iface;


	list_for_each_entry(iface, &p->dm.self.iflist, list) {
		struct cmdu_buff *frm = NULL;
		uint8_t *lldpbuf;
		int ret = 0;


		//fprintf(stderr, "%s: %d  ifname = %s\n", __func__, __LINE__,
		//	iface->ifname);

		frm = cmdu_alloc_default();
		if (!frm) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		frm->data = (uint8_t *)(frm->head + 18);
		frm->tail = frm->data;

		//fprintf(stderr, "%s: head = %p data = %p  tail = %p  end = %p\n",
		//	__func__, frm->head, frm->data, frm->tail, frm->end);

		/* prepare and append TLVs */

		/* lldp tlvs are not compatible with 1905's.
		 * So, the same struct tlv cannot be used here.
		 */
		lldpbuf = calloc(1, 256 * sizeof(uint8_t));
		if (!lldpbuf) {
			cmdu_free(frm);
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		lldpbuf[0] = (LLDP_TLV_CHASSIS_ID << 1) | ((7 & 0x80) >> 7);
		lldpbuf[1] = 7 & 0x7f;
		lldpbuf[2] = LLDP_CHASSIS_ID_SUBTYPE_MAC_ADDRESS;
		memcpy(&lldpbuf[3], iface->aladdr, 6);

		ret = cmdu_put(frm, lldpbuf, 9);
		if (ret) {
			fprintf(stderr, "%s: error: cmdu_put()\n", __func__);
			cmdu_free(frm);
			free(lldpbuf);
			return -1;
		}

		memset(lldpbuf, 0, 256);
		lldpbuf[0] = (LLDP_TLV_PORT_ID << 1) | ((7 & 0x80) >> 7);
		lldpbuf[1] = 7 & 0x7f;
		lldpbuf[2] = LLDP_PORT_ID_SUBTYPE_MAC_ADDRESS;
		memcpy(&lldpbuf[3], iface->macaddr, 6);

		ret = cmdu_put(frm, lldpbuf, 9);
		if (ret) {
			fprintf(stderr, "%s: error: cmdu_put()\n", __func__);
			cmdu_free(frm);
			free(lldpbuf);
			return -1;
		}

		memset(lldpbuf, 0, 256);
		lldpbuf[0] = (LLDP_TLV_TTL << 1) | ((2 & 0x80) >> 7);
		lldpbuf[1] = 2 & 0x7f;
		buf_put_be16(&lldpbuf[2], LLDP_TTL_1905_DEFAULT_VALUE);

		ret = cmdu_put(frm, lldpbuf, 4);
		if (ret) {
			fprintf(stderr, "%s: error: cmdu_put()\n", __func__);
			cmdu_free(frm);
			free(lldpbuf);
			return -1;
		}

		ret = i1905_send_cmdu(iface->priv, MCAST_LLDP, iface->aladdr,
				      ETHERTYPE_LLDP, frm);
		if (ret) {
			fprintf(stderr, "Error sending TOPOLOGY_DISCOVERY\n");
		}

		free(lldpbuf);
		cmdu_free(frm);
	}

	return 0;
}

int i1905_run_topology_discovery(struct i1905_private *p)
{
	struct i1905_interface *iface;


	list_for_each_entry(iface, &p->dm.self.iflist, list) {
		struct cmdu_buff *frm = NULL;
		struct tlv *t;
		int ret = 0;


		//fprintf(stderr, "%s: %d  ifname = %s\n", __func__, __LINE__,
		//	iface->ifname);

		frm = cmdu_alloc_default();
		if (!frm) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		frm->cdata = (struct cmdu_linear *)(frm->head + 18);
		cmdu_set_type(frm, CMDU_TYPE_TOPOLOGY_DISCOVERY);
		cmdu_set_mid(frm, cmdu_get_next_mid());
		CMDU_SET_LAST_FRAGMENT(frm->cdata);

		frm->data = (uint8_t *)(frm->cdata + 1);
		frm->tail = frm->data;


		/* fprintf(stderr, "%s: head = %p data = %p  tail = %p  end = %p\n",
			__func__, frm->head, frm->data, frm->tail, frm->end); */

		/* prepare TLVs */
		t = cmdu_reserve_tlv(frm, 6);
		if (!t) {
			cmdu_free(frm);
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		t->type = TLV_TYPE_AL_MAC_ADDRESS_TYPE;
		t->len = 6;
		memcpy(t->data, iface->aladdr, 6);
		ret = cmdu_put_tlv(frm, t);
		if (ret) {
			fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
			cmdu_free(frm);
			return -1;
		}

		t = cmdu_reserve_tlv(frm, 6);
		if (!t) {
			cmdu_free(frm);
			return -1;
		}

		t->type = TLV_TYPE_MAC_ADDRESS_TYPE;
		t->len = 6;
		memcpy(t->data, iface->macaddr, 6);
		ret = cmdu_put_tlv(frm, t);
		if (ret) {
			fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
			cmdu_free(frm);
			return -1;
		}

		cmdu_put_eom(frm);

		ret = i1905_send_cmdu(iface->priv, MCAST_1905, iface->aladdr,
				      ETHERTYPE_1905, frm);
		if (ret) {
			fprintf(stderr, "Error sending TOPOLOGY_DISCOVERY\n");
		}

		cmdu_free(frm);
	}


	return 0;
}


void topology_timer_cb(atimer_t *t)
{
	struct i1905_private *p = container_of(t, struct i1905_private, topotimer);

	i1905_run_topology_discovery(p);
	i1905_run_bridge_discovery(p);

	timer_set(t, 60000);
}

bool i1905_has_registrar(void *priv, uint8_t freqband)
{
	struct i1905_private *p = priv;

	if (!p)
		return false;

	switch (freqband) {
	case IEEE80211_FREQUENCY_BAND_2_4_GHZ:
		return !!(p->cfg.registrar & I1905_CONFIG_REGISTRAR_2G);
	case IEEE80211_FREQUENCY_BAND_5_GHZ:
		return !!(p->cfg.registrar & I1905_CONFIG_REGISTRAR_5G);
	case IEEE80211_FREQUENCY_BAND_60_GHZ:
	default:
		break;
	}

	return false;
}

int i1905_apconfig_request(void *priv, uint8_t band)
{
	uint8_t freqband = IEEE80211_FREQUENCY_BAND_UNKNOWN;
	struct i1905_private *p = priv;
	bool forall_radios = false;
	int ret = 0;
	int i;
	uint8_t bands[] = { IEEE80211_FREQUENCY_BAND_2_4_GHZ,
			  IEEE80211_FREQUENCY_BAND_5_GHZ,
			  IEEE80211_FREQUENCY_BAND_60_GHZ };


	switch (band) {
	case 0:
	case 0xff:
		forall_radios = true;
		break;
	case 2:
		freqband = IEEE80211_FREQUENCY_BAND_2_4_GHZ;
		break;
	case 5:
		freqband = IEEE80211_FREQUENCY_BAND_5_GHZ;
		break;
	case 60:
		freqband = IEEE80211_FREQUENCY_BAND_60_GHZ;
		break;
	default:
		return -EINVAL;
	}

#if 0
	if (ifname && ifname[0] != '\0') {
		iface = i1905_lookup_interface(p, ifname);
		if (!iface || (iface && !IS_MEDIA_WIFI(iface->media))) {
			fprintf(stderr, "%s: Not a i1905 WiFi interface\n", ifname);
			return -EINVAL;
		}
	}

	if (iface && !forall_radios) {
		if (IS_MEDIA_WIFI_2GHZ(iface->media) && freqband != IEEE80211_FREQUENCY_BAND_2_4_GHZ)
			return -EINVAL;

		if (IS_MEDIA_WIFI_5GHZ(iface->media) && freqband != IEEE80211_FREQUENCY_BAND_5_GHZ)
			return -EINVAL;

		return i1905_send_ap_autoconfig_search(iface->priv, freqband);
	}
#endif

	if (!forall_radios) {
		//if (!i1905_has_registrar(priv, freqband))
		//	return -EINVAL;

		return i1905_send_ap_autoconfig_search(priv, freqband);
	}

	/* for all wifi bands */
	for (i = 0; i < ARRAY_SIZE(bands); i++)
		ret |= i1905_send_ap_autoconfig_search(priv, freqband);

#if 0
	list_for_each_entry(iface, &p->dm.self.iflist, list) {
		if (!IS_MEDIA_WIFI(iface->media))
			continue;

		// FIXME: IS_MEDIA_WIFI_5/2GHZ()...
		//if (freqband != IEEE80211_FREQUENCY_BAND_UNKNOWN && freqband != iface->media)
		//	continue;
		ret |= i1905_send_ap_autoconfig_search(iface->priv, freqband);
	}
#endif

	return ret;
}

int i1905_apconfig_renew(void *priv, uint8_t band)
{
	uint8_t freqband = IEEE80211_FREQUENCY_BAND_UNKNOWN;
	uint8_t bands[] = { IEEE80211_FREQUENCY_BAND_2_4_GHZ,
			  IEEE80211_FREQUENCY_BAND_5_GHZ,
			  IEEE80211_FREQUENCY_BAND_60_GHZ };
	bool forall_radios = false;
	int ret = 0;
	int i;


	switch (band) {
	case 0:
	case 0xff:
		forall_radios = true;
		break;
	case 2:
		freqband = IEEE80211_FREQUENCY_BAND_2_4_GHZ;
		break;
	case 5:
		freqband = IEEE80211_FREQUENCY_BAND_5_GHZ;
		break;
	case 60:
		freqband = IEEE80211_FREQUENCY_BAND_60_GHZ;
		break;
	default:
		return -EINVAL;
	}

	if (!forall_radios) {
		if (!i1905_has_registrar(priv, freqband))
			return -EINVAL;

		return i1905_send_ap_autoconfig_renew(priv, freqband);
	}

	for (i = 0; i < ARRAY_SIZE(bands); i++) {
		if (!i1905_has_registrar(priv, freqband))
			continue;

		ret |= i1905_send_ap_autoconfig_renew(priv, freqband);
	}

	return ret;
}

static int signal_pending;

static void i1905_sighandler(int sig)
{
	signal_pending = sig;
}

int i1905_init(void **priv, void *cfg)
{
	struct i1905_private *p;
	int ret;


	//signal_pending = 0;
	//set_sighandler(SIGINT, i1905_sighandler);
	//set_sighandler(SIGTERM, i1905_sighandler);
	//set_sighandler(SIGHUP, i1905_sighandler);
	set_sighandler(SIGPIPE, SIG_IGN);

	*priv = NULL;
	p = calloc(1, sizeof(struct i1905_private));
	if (!p)
		return -1;


	INIT_LIST_HEAD(&p->extlist);
	sprintf(p->al_ifname, "%s", "i1905");	//TODO:

	p->ctx = ubus_connect(NULL);
	if (!p->ctx) {
		fprintf(stderr, "Failed to connect to ubus\n");
		return -1;
	}

	ubus_add_uloop(p->ctx);

	/* read from config */
	i1905_config_defaults(&p->cfg);
	i1905_reconfig(&p->cfg, NULL);
	i1905_dump_config(&p->cfg);

	fprintf(stderr, "%s:  priv = %p  registrar (2G = %d, 5G = %d))\n",
		__func__, p,
		!!(p->cfg.registrar & I1905_CONFIG_REGISTRAR_2G),
		!!(p->cfg.registrar & I1905_CONFIG_REGISTRAR_5G));


	ret = i1905_init_al(p);
	if (ret)
		goto out_err;


	ret = i1905_publish_object(p, "i1905");
	if (ret)
		goto out_err;

#if 0
	ret = i1905_register_nlevents(p);
	if (ret)
		goto out_err;
#endif

	i1905_load_extensions(p);


	timer_init(&p->hbtimer, heartbeat_timer_cb);
	timer_init(&p->topotimer, topology_timer_cb);
	timer_init(&p->refreshtimer, i1905_periodic_refresh_self);

	timer_set(&p->hbtimer, 1000);
	timer_set(&p->topotimer, 1500);


	*priv = p;
	return 0;

out_err:
	free(p);
	return -1;
}


int i1905_exit(void *ctx)
{

	fprintf(stderr, "TODO\n");
	return 0;
}
