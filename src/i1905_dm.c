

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



#include "cmdu.h"
#include "i1905_dm.h"



int i1905_dm_neighour_update(struct i1905_interface *iface, uint8_t *aladdr,
			     uint8_t *macaddr)
{

	//TODO: lookup aladdr/macaddr in DM
	//	if not available, add to DM
	//	if available, update tsp
	//
	//	if tsp_lastupdated = 0 or > 10 secs, send topo query

	return 0;
}

int i1905_dm_init(struct i1905_dm *dm)
{

	memset(dm->macaddr, 0, 6);

	INIT_LIST_HEAD(&dm->reglist);
	INIT_LIST_HEAD(&dm->iflist);
	INIT_LIST_HEAD(&dm->devlist);

	INIT_LIST_HEAD(&dm->fwd.rulelist);

	return 0;
}

int i1905_dm_free(struct i1905_dm *dm)
{

	//TODO
	return 0;
}
