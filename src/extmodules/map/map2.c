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


struct map_private {
	void *module;
	uint8_t buf[512];
	atimer_t t;
};


static int map_init(void **priv, void *cfg);
static int map_exit(void *priv);



int map_process_cmdu(void *handle, struct cmdu_buff *frm)
{
	uint16_t type;
	struct map_private *priv;
	int ret;

	if (!frm)
		return -1;

	type = cmdu_get_type(frm);

	fprintf(stderr, "%s(): ++++++++++++++++++> type = %s\n", __func__,
		cmdu_type2str(type));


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

	fprintf(stderr, "In timer_cb ---\n");
	fprintf(stderr, "In timer_cb: priv: buf = '%s'\n\n", p->buf);

	timer_set(t, 3000);
}

int map_start(void *priv)
{
	struct map_private *p = (struct map_private *)priv;

	fprintf(stderr, "%s() TODO ====>\n", __func__);

	fprintf(stderr, "Setup timer +++++++++++++++++++++++\n");
	timer_set(&p->t, 1000);

	return 0;
}

int map_stop(void *priv)
{
	struct map_private *p = (struct map_private *)priv;

	fprintf(stderr, "%s() TODO ====>\n", __func__);

	fprintf(stderr, "Delete timer +++++++++++++++++++++++\n");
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

	fprintf(stderr, "Init timer ............\n");
	timer_init(&p->t, timer_cb);
	//timer_set(&p->t, 1000);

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
