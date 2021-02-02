#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>


#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>

#include <easy/easy.h>
#include <wifi.h>


#include "bufutil.h"
#include "util.h"
#include "timer.h"
#include "worker.h"

#include "config.h"
#include "cmdu_ackq.h"
#include "cmdu.h"
#include "1905_tlvs.h"
#include "i1905_dm.h"
#include "i1905.h"
#include "i1905_extension.h"

#include "map2.h"
#include "map2_i.h"


static int map_init(void **priv, void *cfg);
static int map_exit(void *priv);


int map_notify_clients(void *priv, struct cmdu_buff *frm)
{
	struct map_private *p = (struct map_private *)priv;
	struct registered_map_module *m = NULL;
	int len = cmdu_size(frm);
	char frmbuffer[2 * len + 1];
	int ret = 0;


	memset(frmbuffer, 0, 2 * len + 1);
	btostr((uint8_t *)frm->cdata, len, frmbuffer);

	list_for_each_entry(m, &p->rmodlist, list) {
		struct blob_buf bb = {};
		uint16_t type = cmdu_get_type(frm);
		uint16_t mid = cmdu_get_mid(frm);

		memset(&bb, 0, sizeof(bb));
		blob_buf_init(&bb, 0);
		blobmsg_add_u32(&bb, "type", type);
		blobmsg_add_u32(&bb, "mid", mid);
		blobmsg_add_string(&bb, "cmdu", frmbuffer);
		ret = ubus_notify(p->ctx, &p->obj_notify, "i1905.cmdu", bb.head, -1);
		if (ret)
			fprintf(stderr, "Failed to notify map clients...\n");

		blob_buf_free(&bb);
	}

	return ret;
}

int map_process_cmdu(void *priv, struct cmdu_buff *frm)
{
	struct map_private *p = (struct map_private *)priv;
	uint16_t type;
	int ret;


	if (!frm)
		return -1;

	type = cmdu_get_type(frm);

	fprintf(stderr, "%s(): ++++++++++++++++++> type = %s\n", __func__,
		cmdu_type2str(type));

	map_notify_clients(p, frm);	//XXX: testing

	//if (mapftable[type])
	//	ret = mapftable[type](frm->dev_ifname, frm->origin, frm, priv, cookie);

	if (type == CMDU_TYPE_TOPOLOGY_QUERY) {
		struct tlv *t;

		t = cmdu_reserve_tlv(frm, 4);
			if (!t) {
				cmdu_free(frm);
				return -1;
			}

			t->type = MAP_TLV_MULTIAP_PROFILE;
			t->len = 1;
			t->data[0] = MULTIAP_PROFILE_2;

			ret = cmdu_put_tlv(frm, t);
			if (ret) {
				fprintf(stderr, "%s: error: cmdu_put_tlv()\n", __func__);
				cmdu_free(frm);
				return -1;
			}
	}

	return CMDU_OK;
}

void timer_cb(atimer_t *t)
{
	struct map_private *p = container_of(t, struct map_private, t);

	fprintf(stderr, "--- heartbeat ---\n");
	timer_set(t, 1000);
}

int map_start(void *priv)
{
	struct map_private *p = (struct map_private *)priv;

	fprintf(stderr, "%s() TODO ====>\n", __func__);

	fprintf(stderr, "Starting heartbeat...\n");
	timer_set(&p->t, 1000);

	return 0;
}

int map_stop(void *priv)
{
	struct map_private *p = (struct map_private *)priv;

	fprintf(stderr, "%s() TODO ====>\n", __func__);

	fprintf(stderr, "Stopping heartbeat\n");
	timer_del(&p->t);

	return 0;
}


struct i1905_cmdu_extension i1905_map_extension[] = {
	{ .type = CMDU_TYPE_TOPOLOGY_DISCOVERY },
	{ .type = CMDU_TYPE_TOPOLOGY_NOTIFICATION },
	{ .type = CMDU_TYPE_TOPOLOGY_QUERY },
	{ .type = CMDU_TYPE_TOPOLOGY_RESPONSE },
	{ .type = CMDU_TYPE_VENDOR_SPECIFIC },
	{ .type = CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH },
	{ .type = CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE },
	{ .type = CMDU_TYPE_AP_AUTOCONFIGURATION_WSC, .policy = EXTMODULE_CMDU_OVERRIDE},
};


extern struct i1905_extmodule map;
struct i1905_extmodule map = {
	.id = "\x11\x22\x33\x44",
	.name = "map",
	.init = map_init,
	.exit = map_exit,
	.start = map_start,
	.stop = map_stop,
	.ext = i1905_map_extension,
	.num_ext = sizeof(i1905_map_extension)/sizeof(i1905_map_extension[0]),
	.from_newtype = 0x8000,
	.to_newtype = 0x8033,
	.process_cmdu = map_process_cmdu,
};

static int map_init_private(struct map_private *p)
{
	return 0;
}

int map_init(void **priv, void *cfg)
{
	struct map_private *p;

	fprintf(stderr, "%s() ====> &map = %p\n", __func__, &map);
	p = calloc(1, sizeof(struct map_private));
	if (!p)
		return -1;

	*priv = p;
	memset(p->buf, 0, sizeof(p->buf));
	sprintf((char *)p->buf, "plugin 'map' private data");
	p->module = &map;

	if (cfg)
		p->ctx = (struct ubus_context *)cfg;


	INIT_LIST_HEAD(&p->rmodlist);

	map_init_private(p);

	map_publish_object(p, "i1905.map");

	timer_init(&p->t, timer_cb);

	return 0;
}

static int map_exit(void *priv)
{
	if (priv) {
		fprintf(stderr, "%s() free priv data\n", __func__);
		free(priv);
	}

	return 0;
}
