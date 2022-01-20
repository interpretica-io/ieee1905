/*
 * snoop.c - snoop 1905 frames and dump them.
 *
 * Copyright (C) 2022 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */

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

#include "util.h"
#include "timer.h"
#include "cmdu.h"
#include "1905_tlvs.h"
#include "i1905_extension.h"


struct snoop_private {
	void *module;
	int paused;
	struct ubus_context *ctx;
};

static int snoop_init(void **priv, void *cfg);
static int snoop_exit(void *priv);

void snoop_dump_cmdu(struct snoop_private *p, struct cmdu_buff *frm)
{
	int len = cmdu_size(frm);
	uint16_t type = cmdu_get_type(frm);
	uint16_t mid = cmdu_get_mid(frm);
	char frmbuffer[2 * len + 1];
	char originstr[18] = {0};
	struct blob_buf bb = {};
	char alstr[18] = {0};
	char typestr[8] = {0};


	memset(frmbuffer, 0, 2 * len + 1);
	btostr((uint8_t *)frm->cdata, len, frmbuffer);

	memset(&bb, 0, sizeof(bb));
	blob_buf_init(&bb, 0);
	snprintf(typestr, sizeof(typestr), "0x%04x", type);
	blobmsg_add_string(&bb, "type", typestr);
	blobmsg_add_u16(&bb, "mid", mid & 0xffff);
	blobmsg_add_string(&bb, "ifname", frm->dev_ifname);
	hwaddr_ntoa(frm->origin, originstr);
	blobmsg_add_string(&bb, "source", originstr);
	hwaddr_ntoa(frm->aladdr, alstr);
	blobmsg_add_string(&bb, "origin", alstr);
	blobmsg_add_string(&bb, "cmdu", frmbuffer);
	ubus_send_event(p->ctx, IEEE1905_OBJECT".cmdu", bb.head);
	blob_buf_free(&bb);
}

int snoop_process_cmdu(void *priv, struct cmdu_buff *frm)
{
	struct snoop_private *p = (struct snoop_private *)priv;

	if (!p->ctx || !frm)
		return -1;

	if (!p->paused)
		snoop_dump_cmdu(p, frm);

	return CMDU_OK;
}

int snoop_start(void *priv)
{
	struct snoop_private *p = (struct snoop_private *)priv;

	p->paused = 0;

	return 0;
}

int snoop_stop(void *priv)
{
	struct snoop_private *p = (struct snoop_private *)priv;

	p->paused = 1;

	return 0;
}


extern struct i1905_extmodule snoop;
struct i1905_extmodule snoop = {
	.id = "\x10\x20\x30\x40",
	.name = "snoop",
	.init = snoop_init,
	.exit = snoop_exit,
	.start = snoop_start,
	.stop = snoop_stop,
	.process_cmdu = snoop_process_cmdu,
	.num_ext = -1, /* all */
};

int snoop_init(void **priv, void *cfg)
{
	struct snoop_private *p;


	p = calloc(1, sizeof(struct snoop_private));
	if (!p)
		return -1;

	*priv = p;
	p->module = &snoop;
	if (cfg)
		p->ctx = (struct ubus_context *)cfg;

	return 0;
}

static int snoop_exit(void *priv)
{
	struct snoop_private *p = (struct snoop_private *)priv;

	if (p)
		free(p);

	return 0;
}
