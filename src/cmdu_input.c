
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>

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


#include "worker.h"
#include "bufutil.h"
#include "util.h"
#include "timer.h"
#include "config.h"
#include "cmdu.h"
#include "cmdu_ackq.h"
#include "i1905_dm.h"
#include "i1905.h"


// TODO: combine following headers into one
#include "1905_tlvs.h"
#include "lldp_tlvs.h"

#include "i1905_extension.h"


#define CMDU_TYPE_1905_START	0x0000
#define CMDU_TYPE_1905_END	0x0012


int i1905_send_topology_query(struct i1905_interface_private *pif, uint8_t *dest)
{
	struct i1905_interface *iface = i1905_interface_priv(pif);
	struct cmdu_buff *frm = NULL;
	int ret = 0;


	if (!dest)
		return -1;


	fprintf(stderr, "%s: Send TOPOLOGY QUERY to " MACFMT "\n", __func__,
		MAC2STR(dest));

	frm = cmdu_alloc_simple(CMDU_TYPE_TOPOLOGY_QUERY, 0);
	if (!frm) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	cmdu_put_eom(frm);

	ret = i1905_send_cmdu(iface->priv, dest, iface->aladdr,
			      ETHERTYPE_1905, frm);
	if (ret) {
		fprintf(stderr, "Error sending TOPOLOGY QUERY\n");
	}

	cmdu_free(frm);

	return 0;
}

int i1905_send_topology_response(struct i1905_interface_private *pif,
				 uint8_t *dest, uint16_t mid)
{
	struct i1905_interface *iface = i1905_interface_priv(pif);
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct tlv_device_bridge_caps *brcaps;
	//struct tlv_non1905_neighbor *non1905;
	struct tlv_device_info *devinfo;
	struct tlv_1905neighbor *nbrs;
	//struct i1905_device *rdev = NULL;
	struct i1905_interface *ifs;
	struct cmdu_buff *resp;

	struct i1905_neighbor_interface *nif;
	struct i1905_interface *lif;

	struct tlv *t;
	int ret = 0;
	int i = 0;



	resp = cmdu_alloc_simple(CMDU_TYPE_TOPOLOGY_RESPONSE, mid);
	if (!resp) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	t = tlv_alloc(256);
	if (!t) {
		cmdu_free(resp);
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_DEVICE_INFORMATION_TYPE;
	t->len = sizeof(*devinfo);
	devinfo = (struct tlv_device_info *)t->data;
	memcpy(devinfo->aladdr, iface->aladdr, 6);
	i = 0;
	list_for_each_entry(ifs, &self->iflist, list) {
		memcpy(devinfo->interface[i].macaddr, ifs->macaddr, 6);
		buf_put_be16((uint8_t *)&devinfo->interface[i].mediatype, ifs->media);
		if (devinfo->interface[i].sizeof_mediainfo) {
			memcpy(devinfo->interface[i].mediainfo,
			       ifs->mediainfo,
			       devinfo->interface[i].sizeof_mediainfo);
		}

		t->len += sizeof(struct local_interface) +
				devinfo->interface[i].sizeof_mediainfo;
		i++;
	}
	devinfo->num_interface = i;

	ret = cmdu_put_tlv(resp, t);
	if (ret) {
		fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
		cmdu_free(resp);
		tlv_free_linear(t);
		return -1;
	}
	tlv_free_linear(t);


	/* append bridge-caps, if present */
	if (iface->is_brif) {
		int bridx;


		t = tlv_alloc(128);
		if (!t) {
			cmdu_free(resp);
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		bridx = if_isbridge_interface(iface->ifname);
		if (bridx > 0) {
			char brname[16] = {0};
			char brifs[32][16] = {0};
			int n = 32;
			struct device_bridge_tuple *tuple;


			if_indextoname(bridx, brname);
			ret = br_get_iflist(brname, &n, brifs);
			if (ret)
				goto next_tlv;

			t->type = TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES;
			t->len = sizeof(*brcaps) + sizeof(*tuple);
			brcaps = (struct tlv_device_bridge_caps *)t->data;
			brcaps->num_tuples = 1;
			tuple = brcaps->tuple;
			tuple->num_macaddrs = n;
			for (i = 0; i < n; i++) {
				uint8_t macaddr[6] = {0};

				if_gethwaddr(brifs[i], macaddr);
				memcpy(tuple->addr[i].macaddr, macaddr, 6);
				t->len += 6;
			}
			ret = cmdu_put_tlv(resp, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(resp);
				tlv_free_linear(t);
				return -1;
			}
		}

		tlv_free_linear(t);
	}


next_tlv:
	//TODO: non1905 nbrs tlv

	list_for_each_entry(lif, &self->iflist, list) {
		fprintf(stderr, "%s: Adding 1905nbr for iface " MACFMT "\n",
			__func__, MAC2STR(lif->macaddr));

		/* append 1905 neighbors */
		t = tlv_alloc(256);
		if (!t) {
			cmdu_free(resp);
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		t->type = TLV_TYPE_NEIGHBOR_DEVICE_LIST;
		t->len = sizeof(*nbrs);
		nbrs = (struct tlv_1905neighbor *)t->data;
		memcpy(nbrs->local_macaddr, lif->macaddr, 6);
		i = 0;

		list_for_each_entry(nif, &lif->nbriflist, list) {
			struct i1905_neighbor *nbr = &nbrs->nbr[i++];

			t->len += sizeof(*nbr);
			memcpy(nbr->aladdr, nif->aladdr, 6);
			nbr->has_bridge = nif->has_bridge ? 0x8 : 0;

			ret = cmdu_put_tlv(resp, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(resp);
				tlv_free_linear(t);
				return -1;
			}
			tlv_free_linear(t);
		}
	}


#if 0
	/* append 1905 neighbors */
	t = tlv_alloc(256);
	if (!t) {
		cmdu_free(resp);
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	t->type = TLV_TYPE_NEIGHBOR_DEVICE_LIST;
	t->len = sizeof(*nbrs);
	nbrs = (struct tlv_1905neighbor *)t->data;
	memcpy(nbrs->local_macaddr, iface->macaddr, 6);

	i = 0;
	list_for_each_entry(rdev, &self->topology.devlist, list) {
		struct i1905_neighbor *nbr = &nbrs->nbr[i++];

		t->len += sizeof(*nbr);
		memcpy(nbr->aladdr, rdev->aladdr, 6);
		nbr->has_bridge = rdev->num_brtuple ? 0x8 : 0;
	}
	ret = cmdu_put_tlv(resp, t);
	if (ret) {
		fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
		cmdu_free(resp);
		tlv_free_linear(t);
		return -1;
	}
	tlv_free_linear(t);
#endif

	cmdu_put_eom(resp);

	ret = i1905_send_cmdu(pif, dest, iface->aladdr, ETHERTYPE_1905, resp);
	if (ret) {
		fprintf(stderr, "Error sending TOPOLOGY_RESPONSE\n");
	}

	return 0;
}

int i1905_send_link_metric_response(struct i1905_interface_private *pif,
				    uint8_t *dest, uint8_t *neighbor,
				    uint8_t query_type, uint16_t mid)
{
	struct i1905_interface *iface = i1905_interface_priv(pif);
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct i1905_device *rdev = NULL;
	bool forall_neighbors = false;
	struct cmdu_buff *resp;
	struct tlv *t;
	int ret;



	resp = cmdu_alloc_simple(CMDU_TYPE_LINK_METRIC_RESPONSE, mid);
	if (!resp) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	fprintf(stderr, "Link Query for " MACFMT "\n", MAC2STR(neighbor));
	if (!neighbor || hwaddr_is_zero(neighbor))
		forall_neighbors = true;


	if (!forall_neighbors) {
		rdev = i1905_dm_neighbor_lookup(iface, neighbor);
		if (!rdev) {
			struct tlv_linkmetric_result *res;

			t = tlv_alloc(4);
			if (!t) {
				cmdu_free(resp);
				fprintf(stderr, "%s: -ENOMEM\n", __func__);
				return -1;
			}

			t->type = TLV_TYPE_LINK_METRIC_RESULT_CODE;
			t->len = sizeof(*res);
			res = (struct tlv_linkmetric_result *)t->data;
			res->code = LINKMETRIC_RESULT_INVALID_NEIGHBOR;

			ret = cmdu_put_tlv(resp, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(resp);
				tlv_free_linear(t);
				return -1;
			}

			tlv_free_linear(t);
			goto out_send;
		}
	}


	if (query_type == LINKMETRIC_QUERY_TYPE_TX ||
		query_type == LINKMETRIC_QUERY_TYPE_BOTH) {

		list_for_each_entry(rdev, &self->topology.devlist, list) {
			struct i1905_neighbor_interface *nif;
			struct tlv_tx_linkmetric *txl;
			struct i1905_interface *lif;
			int i = 0;


			if (!forall_neighbors && memcmp(rdev->aladdr, neighbor, 6))
				continue;

			t = tlv_alloc(256);
			if (!t) {
				cmdu_free(resp);
				fprintf(stderr, "%s: -ENOMEM\n", __func__);
				return -1;
			}

			t->type = TLV_TYPE_TRANSMITTER_LINK_METRIC;
			t->len = sizeof(*txl);
			txl = (struct tlv_tx_linkmetric *)t->data;

			memcpy(txl->aladdr, iface->aladdr, 6);
			memcpy(txl->neighbor_aladdr, rdev->aladdr, 6);

			list_for_each_entry(lif, &self->iflist, list) {
				list_for_each_entry(nif, &lif->nbriflist, list) {
					struct tx_link_info *txlinfo;

					if (memcmp(nif->aladdr, rdev->aladdr, 6))
						continue;

					txlinfo = (struct tx_link_info *)&txl->link[i];

					memcpy(txlinfo->local_macaddr, lif->macaddr, 6);
					memcpy(txlinfo->neighbor_macaddr, nif->macaddr, 6);
					BUF_PUT_BE16(txlinfo->mediatype, nif->media);
					txlinfo->has_bridge = nif->has_bridge ? 1 : 0;
					BUF_PUT_BE32(txlinfo->errors, nif->metric.tx_errors);
					BUF_PUT_BE32(txlinfo->packets, nif->metric.tx_packets);
					BUF_PUT_BE16(txlinfo->max_throughput, nif->metric.max_rate);
					BUF_PUT_BE16(txlinfo->availability, nif->metric.available);
					BUF_PUT_BE16(txlinfo->phyrate, nif->metric.max_phyrate);
					t->len += sizeof(*txlinfo);
					i++;
				}
			}

			ret = cmdu_put_tlv(resp, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(resp);
				tlv_free_linear(t);
				return -1;
			}
			tlv_free_linear(t);
		}
	}


	if (query_type == LINKMETRIC_QUERY_TYPE_RX ||
		query_type == LINKMETRIC_QUERY_TYPE_BOTH) {

		list_for_each_entry(rdev, &self->topology.devlist, list) {
			struct i1905_neighbor_interface *nif;
			struct tlv_rx_linkmetric *rxl;
			struct i1905_interface *lif;
			int i = 0;


			if (!forall_neighbors && memcmp(rdev->aladdr, neighbor, 6))
				continue;


			t = tlv_alloc(256);
			if (!t) {
				cmdu_free(resp);
				fprintf(stderr, "%s: -ENOMEM\n", __func__);
				return -1;
			}

			t->type = TLV_TYPE_RECEIVER_LINK_METRIC;
			t->len = sizeof(*rxl);
			rxl = (struct tlv_rx_linkmetric *)t->data;

			memcpy(rxl->aladdr, iface->aladdr, 6);
			memcpy(rxl->neighbor_aladdr, rdev->aladdr, 6);

			list_for_each_entry(lif, &self->iflist, list) {
				list_for_each_entry(nif, &lif->nbriflist, list) {
					struct rx_link_info *rxlinfo;

					if (memcmp(nif->aladdr, rdev->aladdr, 6))
						continue;

					rxlinfo = (struct rx_link_info *)&rxl->link[i];

					memcpy(rxlinfo->local_macaddr, lif->macaddr, 6);
					memcpy(rxlinfo->neighbor_macaddr, nif->macaddr, 6);
					BUF_PUT_BE16(rxlinfo->mediatype, nif->media);
					BUF_PUT_BE32(rxlinfo->errors, nif->metric.rx_errors);
					BUF_PUT_BE32(rxlinfo->packets, nif->metric.rx_packets);
					if (IS_MEDIA_WIFI(nif->media))
						rxlinfo->rssi = nif->metric.rssi;
					else
						rxlinfo->rssi = 0xff;

					t->len += sizeof(*rxlinfo);
					i++;
				}
			}

			ret = cmdu_put_tlv(resp, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(resp);
				tlv_free_linear(t);
				return -1;
			}
			tlv_free_linear(t);
		}
	}


out_send:
	cmdu_put_eom(resp);

	ret = i1905_send_cmdu(pif, dest, iface->aladdr, ETHERTYPE_1905, resp);
	if (ret) {
		fprintf(stderr, "Error sending LINK_METRIC_RESPONSE\n");
	}

	return ret;
}

int i1905_handle_topology_discovery(struct i1905_interface_private *pif,
				    struct cmdu_buff *rxf)
{
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_AL_MAC_ADDRESS_TYPE, .present = TLV_PRESENT_ONE },
		[1] = { .type = TLV_TYPE_MAC_ADDRESS_TYPE, .present = TLV_PRESENT_ONE },
	};
	struct tlv *tv[2][16];
	uint8_t aladdr_origin[6] = {0};
	uint8_t macaddr_origin[6] = {0};
	int ret;


	cmdu_parse_tlvs(rxf, tv, a_policy, 2);

	if (tv[0][0])
		memcpy(aladdr_origin, tv[0][0]->data, tlv_length(tv[0][0]));

	if (tv[1][0])
		memcpy(macaddr_origin, tv[1][0]->data, tlv_length(tv[1][0]));


	if (hwaddr_is_zero(macaddr_origin)) {
		fprintf(stderr,
			"%s: Discard topo discovery from src = 0!\n",
			__func__);

		return -1;
	}

	ret = i1905_dm_neighbor_discovered(i1905_interface_priv(pif),
					   aladdr_origin, macaddr_origin);
	if (ret) {
		fprintf(stderr,
			"%s: Error updating DM for discovered neighbor " MACFMT"\n",
			__func__, MAC2STR(macaddr_origin));

		return -1;
	}

	return 0;
}

int i1905_handle_topology_notification(struct i1905_interface_private *pif,
				       struct cmdu_buff *rxf)
{
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_AL_MAC_ADDRESS_TYPE, .present = TLV_PRESENT_ONE },
	};
	struct tlv *tv[1][16];
	uint8_t aladdr_origin[6] = {0};
	int ret;


	fprintf(stderr, "%s -------------->\n", __func__);

	cmdu_parse_tlvs(rxf, tv, a_policy, 1);

	if (tv[0][0])
		memcpy(aladdr_origin, tv[0][0]->data, tlv_length(tv[0][0]));


	if (hwaddr_is_zero(aladdr_origin)) {
		fprintf(stderr,
			"%s: Discard topo notification from aladdr = 0!\n",
			__func__);

		return -1;
	}

	ret = i1905_dm_neighbor_changed(i1905_interface_priv(pif),
					aladdr_origin);
	if (ret) {
		fprintf(stderr,
			"%s: Error handling neighbor " MACFMT" change notification\n",
			__func__, MAC2STR(aladdr_origin));
	}

	/* query what changed? */
	ret = i1905_send_topology_query(pif, aladdr_origin);

	return ret;
}

int i1905_handle_topology_query(struct i1905_interface_private *pif,
				struct cmdu_buff *rxf)
{
	return i1905_send_topology_response(pif, rxf->origin, cmdu_get_mid(rxf));
}

int i1905_handle_topology_response(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_DEVICE_INFORMATION_TYPE, .present = TLV_PRESENT_ONE },
		[1] = { .type = TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES, .present = TLV_PRESENT_MORE },
		[2] = { .type = TLV_TYPE_NON_1905_NEIGHBOR_DEVICE_LIST, .present = TLV_PRESENT_MORE },
		[3] = { .type = TLV_TYPE_NEIGHBOR_DEVICE_LIST, .present = TLV_PRESENT_MORE },
		[4] = { .type = TLV_TYPE_POWER_OFF_INTERFACE, .present = TLV_PRESENT_MORE},
		[5] = { .type = TLV_TYPE_L2_NEIGHBOR_DEVICE, .present = TLV_PRESENT_MORE },
	};
	struct tlv *tv[6][16];
	uint8_t aladdr_origin[6] = {0};
	int ret;


	cmdu_parse_tlvs(rxf, tv, a_policy, 6);


	if (tv[0][0]) {
		struct tlv_device_info *devinfo =
				(struct tlv_device_info *)tv[0][0]->data;

		if (hwaddr_is_zero(devinfo->aladdr)) {
			fprintf(stderr, "%s: Discard topo response from aladdr = 0!\n",
				__func__);

			return -1;
		}

		memcpy(aladdr_origin, devinfo->aladdr, 6);
		ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
					       aladdr_origin, tv[0][0]);
	}

	if (tv[1][0]) {
		int num = 0;

		while (tv[1][num]) {
			ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
						       aladdr_origin, tv[1][num]);
			if (ret)
				break;
			num++;
		}
	}

	if (tv[2][0]) {
		int num = 0;

		while (tv[2][num]) {
			ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
						       aladdr_origin, tv[2][num]);
			if (ret)
				break;
			num++;
		}
	}

	if (tv[3][0]) {
		int num = 0;

		while (tv[3][num]) {
			ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
						       aladdr_origin, tv[3][num]);
			if (ret)
				break;
			num++;
		}
	}

	//TODO: tv[4], tv[5]

	return 0;
}

int i1905_handle_vendor_request(struct i1905_interface_private *pif,
				struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_link_metric_query(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_LINK_METRIC_QUERY, .present = TLV_PRESENT_ONE },
	};
	struct tlv_linkmetric_query *lq;
	struct tlv *tv[1][16];
	uint8_t nbr[6] = {0};
	int ret;


	cmdu_parse_tlvs(rxf, tv, a_policy, 1);

	if (!tv[0][0]) {
		fprintf(stderr, "%s: Invalid LINK METRIC QUERY!\n", __func__);
		return -1;
	}


	lq = (struct tlv_linkmetric_query *)tv[0][0]->data;

	if (lq->query_type > LINKMETRIC_QUERY_TYPE_BOTH)
		return -1;

	if (lq->nbr_type == LINKMETRIC_QUERY_NEIGHBOR_SPECIFIC) {
		if (tlv_length(tv[0][0]) != sizeof(*lq))
			return -1;

		memcpy(nbr, lq->nbr_macaddr, 6);
		if (hwaddr_is_zero(nbr)) {
			fprintf(stderr, "%s: Discard link query for nbr-aladdr = 0!\n",
				__func__);

			return -1;
		}
	}

	ret = i1905_send_link_metric_response(pif, rxf->origin, nbr,
					      lq->query_type,
					      cmdu_get_mid(rxf));

	return ret;
}

int i1905_handle_link_metric_response(struct i1905_interface_private *pif,
				      struct cmdu_buff *rxf)
{
	struct tlv_policy a_policy[] = {
		[0] = { .type = TLV_TYPE_TRANSMITTER_LINK_METRIC, .present = TLV_PRESENT_MORE},
		[1] = { .type = TLV_TYPE_RECEIVER_LINK_METRIC, .present = TLV_PRESENT_MORE},
	};
	struct tlv *tv[2][16];
	int num = 0;
	int ret;


	cmdu_parse_tlvs(rxf, tv, a_policy, 2);


	while (tv[0][num]) {
		struct tlv_tx_linkmetric *txl =
			(struct tlv_tx_linkmetric *)tv[0][num]->data;

		if (hwaddr_is_zero(txl->aladdr) ||
			hwaddr_is_zero(txl->neighbor_aladdr)) {

			fprintf(stderr, "%s: Discard Tx-link response\n",
				__func__);

			return -1;
		}

		ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
					       txl->aladdr, tv[0][num]);

		if (ret)
			break;
		num++;
	}

	num = 0;
	while (tv[1][num]) {
		struct tlv_rx_linkmetric *rxl =
			(struct tlv_rx_linkmetric *)tv[1][num]->data;

		if (hwaddr_is_zero(rxl->aladdr) ||
			hwaddr_is_zero(rxl->neighbor_aladdr)) {

			fprintf(stderr, "%s: Discard Rx-link response\n",
				__func__);

			return -1;
		}

		ret = i1905_dm_neighbor_update(i1905_interface_priv(pif),
					       rxl->aladdr, tv[1][num]);

		if (ret)
			break;
		num++;
	}


	return 0;
}

int i1905_handle_ap_autoconfig_search(struct i1905_interface_private *pif,
				      struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_ap_autoconfig_response(struct i1905_interface_private *pif,
				        struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_ap_autoconfig_renew(struct i1905_interface_private *pif,
				     struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_ap_autoconfig_wsc(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_pbc_notification(struct i1905_interface_private *pif,
				  struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_pbc_join_notification(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_higherlayer_query(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_higherlayer_response(struct i1905_interface_private *pif,
				      struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_interface_power_request(struct i1905_interface_private *pif,
					 struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_interface_power_response(struct i1905_interface_private *pif,
					  struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_generic_phy_query(struct i1905_interface_private *pif,
				   struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}

int i1905_handle_generic_phy_response(struct i1905_interface_private *pif,
				      struct cmdu_buff *rxf)
{
	//TODO
	return 0;
}


typedef int (*cmdu_handler_t)(struct i1905_interface_private *ifp,
			      struct cmdu_buff *rxf);

static const cmdu_handler_t i1905ftable[] = {
	[0x00] = i1905_handle_topology_discovery,
	[0x01] = i1905_handle_topology_notification,
	[0x02] = i1905_handle_topology_query,
	[0x03] = i1905_handle_topology_response,
	[0x04] = i1905_handle_vendor_request,
	[0x05] = i1905_handle_link_metric_query,
	[0x06] = i1905_handle_link_metric_response,
	[0x07] = i1905_handle_ap_autoconfig_search,
	[0x08] = i1905_handle_ap_autoconfig_response,
	[0x09] = i1905_handle_ap_autoconfig_wsc,
	[0x0a] = i1905_handle_ap_autoconfig_renew,
	[0x0b] = i1905_handle_pbc_notification,
	[0x0c] = i1905_handle_pbc_join_notification,
	[0x0d] = i1905_handle_higherlayer_query,
	[0x0e] = i1905_handle_higherlayer_response,
	[0x0f] = i1905_handle_interface_power_request,
	[0x10] = i1905_handle_interface_power_response,
	[0x11] = i1905_handle_generic_phy_query,
	[0x12] = i1905_handle_generic_phy_response,
};


int i1905_process_cmdu(struct i1905_interface_private *pif, struct cmdu_buff *rxf)
{
	struct i1905_private *priv;
	uint16_t type, mid;
	uint8_t *src;
	cmdu_res_t res;
	int ret;


	if (!rxf->cdata) {
		cmdu_free(rxf);
		return -1;
	}

	priv = pif->i1905private;	//TODO: improve

	type = buf_get_be16((uint8_t *)&rxf->cdata->hdr.type);
	mid = buf_get_be16((uint8_t *)&rxf->cdata->hdr.mid);
	src = rxf->head + 6;

	fprintf(stderr, "%s: from src " MACFMT ", type = %hu\n",
			__func__, MAC2STR(src), type);


	res = extmodule_maybe_process_cmdu(&priv->extlist, rxf);
	switch (res) {
	case CMDU_NOK:
		break;
	case CMDU_DROP:
		break;
	case CMDU_OK:
		break;
	default:
		break;
	}


	if (type >= CMDU_TYPE_1905_END) {
		fprintf(stderr, "%s: Unknown cmdu!\n", __func__);
		return -1;
	}

	if (is_cmdu_type_response(type)) {
		/* discard responses with no matching request awaiting */
		ret = cmdu_ackq_dequeue(&pif->txack_q, type, mid, src);
		if (ret) {
			fprintf(stderr, "%s: drop unexpected CMDU (mid = %d)\n",
				__func__, mid);
			return -1;
		}
	}

	if (i1905ftable[type])
		ret = i1905ftable[type](pif, rxf);


	return ret;
}
