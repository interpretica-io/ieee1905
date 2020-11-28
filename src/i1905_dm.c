

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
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


#include "cmdu.h"
#include "i1905_dm.h"

#include "1905_defs.h"
#include "i1905_tlvs.h"
#include "lldp_tlvs.h"


struct i1905_interface *i1905_dm_neighbor_interface_create(void)
{
	struct i1905_interface *rif;

	rif = calloc(1, sizeof(*rif));
	if (!rif) {
		fprintf(stderr, "-ENOMEM\n");
		return NULL;
	}

	INIT_LIST_HEAD(&rif->vendorlist);
	INIT_LIST_HEAD(&rif->nbrlist);
	INIT_LIST_HEAD(&rif->iflinklist);

	return rif;
}

struct i1905_device *i1905_dm_neighbor_create(void)
{
	struct i1905_device *rdev;

	rdev = calloc(1, sizeof(*rdev));
	if (!rdev) {
		fprintf(stderr, "-ENOMEM\n");
		return NULL;
	}

	INIT_LIST_HEAD(&rdev->ipv4list);
	INIT_LIST_HEAD(&rdev->ipv6list);
	INIT_LIST_HEAD(&rdev->vendorlist);
	INIT_LIST_HEAD(&rdev->iflist);
	INIT_LIST_HEAD(&rdev->non1905_nbrlist);
	INIT_LIST_HEAD(&rdev->nbrlist);
	INIT_LIST_HEAD(&rdev->l2_nbrlist);
	INIT_LIST_HEAD(&rdev->brlist);
	INIT_LIST_HEAD(&rdev->reglist);

	return rdev;
}


struct i1905_device *i1905_dm_neighbor_lookup(struct i1905_interface *iface,
					      uint8_t *aladdr)
{
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct i1905_device *rdev = NULL;

	//TODO: improve lookup

	list_for_each_entry(rdev, &self->topology.devlist, list) {
		if (hwaddr_equal(rdev->aladdr, aladdr))
			break;
	}

	return rdev;
}

int i1905_dm_neighbor_update(struct i1905_interface *iface, uint8_t *aladdr,
			     struct tlv *t)
{
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct i1905_interface *rif = NULL;
	struct i1905_device *rdev = NULL;
	int origin = 0;
	int found = 0;
	int ret;

	rdev = i1905_dm_neighbor_lookup(iface, aladdr);
	if (!rdev) {
		fprintf(stderr, "ALERT! received topo response without request!\n");
		return -1;
	}

	switch (t->type) {
	case TLV_TYPE_DEVICE_INFORMATION_TYPE:
		break;
	case TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES:
		break;
	case TLV_TYPE_NON_1905_NEIGHBOR_DEVICE_LIST:
		break;
	case TLV_TYPE_NEIGHBOR_DEVICE_LIST:
		break;
	case TLV_TYPE_POWER_OFF_INTERFACE:
		break;
	case TLV_TYPE_L2_NEIGHBOR_DEVICE:
		break;
	default:
		fprintf(stderr, "%s: Unhandled TLV %d\n", __func__, t->type);
		break;
	}

	return 0;
}

int i1905_dm_neighbor_discovered(struct i1905_interface *iface, uint8_t *aladdr,
				 uint8_t *macaddr)
{
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct i1905_interface *rif = NULL;
	struct i1905_device *rdev = NULL;



	/* This function looksup neighbor device in DM.
	 * If present, then updates tsp.
	 * Moreover, if last-updated-tsp = 0 or > 10s, sends topo query.
	 */

	rdev = i1905_dm_neighbor_lookup(iface, aladdr);
	if (!rdev) {
		rdev = i1905_dm_neighbor_create();
		if (!rdev) {
			fprintf(stderr, "%s: failed to create nbr-device\n", __func__);
			return -1;
		}

		memcpy(rdev->aladdr, aladdr, 6);
		list_add_tail(&rdev->list, &self->topology.devlist);
	}

	//TODO: update timestamp of rdev

	/* record macaddr of origin interface if not already done */
	if (macaddr && !hwaddr_equal(aladdr, macaddr)) {

		list_for_each_entry(rif, &rdev->iflist, list) {
			if (hwaddr_equal(rif->macaddr, macaddr)) {
				/* nothing to do; origin is already known */
				return 0;
			}
		}

		rif = i1905_dm_neighbor_interface_create();
		if (!rif) {
			fprintf(stderr, "%s: failed to create nbr-iface\n", __func__);
			return -1;
		}

		memcpy(rif->macaddr, macaddr, 6);
		memcpy(rif->aladdr, aladdr, 6);
		rif->device = rdev;
		rif->priv = NULL;

		list_add_tail(&rif->list, &rdev->iflist);
	}

	return 0;
}

int i1905_dm_neighbor_changed(struct i1905_interface *iface, uint8_t *aladdr)
{
	struct i1905_selfdevice *self = (struct i1905_selfdevice *)iface->device;
	struct i1905_device *rdev = NULL;


	/* This function looksup neighbor device in DM.
	 * If present, then updates tsp and flag 'changed'.
	 * Moreover, it sends topo query to know what changed.
	 */

	rdev = i1905_dm_neighbor_lookup(iface, aladdr);
	if (!rdev) {
		rdev = i1905_dm_neighbor_create();
		if (!rdev) {
			fprintf(stderr,
				"%s: failed to create nbr-device\n", __func__);
			return -1;
		}

		memcpy(rdev->aladdr, aladdr, 6);
		list_add_tail(&rdev->list, &self->topology.devlist);
	}

	//TODO: update timestamp of rdev
	rdev->changed = true;

	//TODO: send topo query

	return 0;
}

int i1905_dm_init(struct i1905_dm *dm)
{
	struct i1905_selfdevice *self = &dm->self;

	memset(self, 0, sizeof(*self));

	self->version = I1905_VERSION_DOT_1A;
	self->regband = I1905_REGISTRAR_NONE;
	self->num_interface = 0;
	INIT_LIST_HEAD(&self->iflist);

	self->fwd.allow = true;
	INIT_LIST_HEAD(&self->fwd.rulelist);

	self->topology.enable = 0;
	self->topology.status = 0;
	self->topology.num_devices = 0;
	INIT_LIST_HEAD(&self->topology.devlist);

	self->security.method = I1905_SECURITY_PBC;

	INIT_LIST_HEAD(&self->reglist);

	return 0;
}

int i1905_dm_free(struct i1905_dm *dm)
{

	//TODO
	return 0;
}
