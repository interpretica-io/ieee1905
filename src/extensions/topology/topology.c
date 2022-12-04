/*
 * topology.c - build full network topology of the 1905 nodes.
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


#define IEEE1905_OBJECT_TOPOLOGY	"ieee1905.topology"

#define TOPOLOGY_RESPONSE		0x1

static int topology_init(void **priv, struct i1905_context *ieee1905);
static int topology_exit(void *priv);

struct getter_context {
	atimer_t t;
	uint32_t tmo;
	int retry;
	uint8_t state;
	uint16_t request;
	void *module;
	void *node;
};

struct node {
	struct getter_context *gt;
	int probed;
	int invalid;
	uint32_t rbitmap;
	uint8_t macaddr[6];
	uint8_t local_ifmacaddr[6];
	int num_neighbor;
	struct list_head list;	/* next in probe list */
	struct list_head nbrlist;
};

struct net {
	int run;
	int num_nodes;
	int pnext;
	struct list_head probelist;
};


struct topology_private {
	void *module;
	uint16_t types[16];
	int num_types;
	int paused;
	atimer_t t;
	struct net *network;
	uint8_t alid[6];
	struct i1905_context ieee1905;
	struct ubus_context *ctx;
	struct ubus_object obj;
};



void print_list(const char *label, struct list_head *h)
{
	struct node *n;

	printf("-%s-\n", label);
	list_for_each_entry(n, h, list) {
		printf(MACFMT", ", MAC2STR(n->macaddr));
	}
	printf("\n");
}

int topology_send_cmdu(struct topology_private *priv, struct cmdu_buff *cmdu,
		       uint8_t *dst)
{
	uint16_t type = cmdu_get_type(cmdu);
	uint16_t mid = cmdu_get_mid(cmdu);

	return ieee1905_send_cmdu(&priv->ieee1905, dst, NULL, type, &mid,
				  cmdu->data, cmdu->datalen);
}

int topology_query(struct topology_private *priv, uint16_t cmdu_type,
		   struct node *dev, uint8_t *dst)
{
	uint32_t resp_timeout = 2; /* in seconds */
	struct getter_context *gt = dev->gt;
	struct cmdu_buff *req;
	uint16_t mid = 0;
	int ret = 0;


	req = cmdu_alloc_simple(cmdu_type, &mid);
	if (!req) {
		fprintf(stderr, "%s: -ENOMEM\n", __func__);
		return -1;
	}

	/* fprintf(stderr, "topology: prepare CMDU 0x%04x --> " MACFMT "\n",
		cmdu_type, MAC2STR(dst)); */

	switch (cmdu_type) {
	case CMDU_TYPE_TOPOLOGY_QUERY:
		break;
	default:
		fprintf(stderr, "%s: Unexpected cmdu 0x%04x\n", __func__, cmdu_type);
		break;
	}

	cmdu_put_eom(req);
	ret = topology_send_cmdu(priv, req, dst);
	if (!ret) {
		gt->retry = 0;
		gt->tmo = resp_timeout * 1000;
		timer_set(&gt->t, gt->tmo);
	}

	cmdu_free(req);
	return ret;
}

void getter_timer_cb(atimer_t *t)
{
	struct getter_context *gt = container_of(t, struct getter_context, t);
	struct topology_private *p = (struct topology_private *)gt->module;
	struct node *dev = (struct node *)gt->node;
	int ret;


	if (dev->invalid)
		return;

	switch (gt->request) {
	case CMDU_TYPE_TOPOLOGY_QUERY:
		if (!!(dev->rbitmap & TOPOLOGY_RESPONSE))
			return;
		break;

	case 0xffff:
	default:
		return;
	}

	ret = topology_query(p, gt->request, dev, dev->macaddr);
	if (ret) {
		if (gt->retry++ < 1) {
			timer_set(&gt->t, 500);
			return;
		}

		if (!(dev->rbitmap & TOPOLOGY_RESPONSE))
			dev->invalid = true;
	}
}

int topology_alloc_getter(struct topology_private *p, struct node *dev)
{
	dev->gt = calloc(1, sizeof(struct getter_context));
	if (!dev->gt)
		return -1;

	timer_init(&dev->gt->t, getter_timer_cb);
	dev->gt->module = p;
	dev->gt->node = dev;

	return 0;
}

int topology_free_getter(struct node *dev)
{
	if (!dev->gt)
		return 0;

	timer_del(&dev->gt->t);
	dev->gt->node = NULL;
	dev->gt->module = NULL;
	free(dev->gt);
	dev->gt = NULL;

	return 0;
}

int topology_sched_getter(struct topology_private *p, struct node *n,
			  uint16_t cmdutype, uint32_t after_ms)
{
	n->gt->request = cmdutype;
	return timer_set(&n->gt->t, after_ms);
}

struct node *topology_lookup_node(uint8_t *macaddr, struct list_head *list)
{
	struct node *n;

	list_for_each_entry(n, list, list) {
		if (!memcmp(n->macaddr, macaddr, 6)) {
			return n;
		}
	}

	return NULL;
}

struct node *topology_alloc_node(uint8_t *macaddr)
{
	struct node *n;

	if (!macaddr /* || hwadddr_is_zero(macaddr) */)
		return NULL;

	n = calloc(1, sizeof(*n));
	if (!n)
		return NULL;

	memcpy(n->macaddr, macaddr, 6);
	INIT_LIST_HEAD(&n->nbrlist);
	n->probed = 0;
	return n;
}

void topology_free_neighbors_of_node(struct node *n)
{
	struct node *d, *tmp;

	if (!n)
		return;

	list_for_each_entry_safe(d, tmp, &n->nbrlist, list) {
		list_del(&d->list);
		free(d);
	}
	n->num_neighbor = 0;
}

void topology_free_node(struct node *n)
{
	if (n) {
		topology_free_neighbors_of_node(n);
		free(n);
	}
}

struct net *topology_alloc_net(void)
{
	struct net *n = calloc(1, sizeof(*n));

	if (!n)
		return NULL;

	INIT_LIST_HEAD(&n->probelist);
	n->num_nodes = 0;
	n->run = 1;

	return n;
}

struct topology_private *alloc_topology(void)
{
	struct topology_private *p;

	p = calloc(1, sizeof(*p));
	if (!p)
		return NULL;

	p->network = topology_alloc_net();
	if (!p->network) {
		free(p);
		return NULL;
	}

	return p;
}

int topology_alloc_root_node(struct topology_private *priv, uint8_t *aladdr)
{
	struct node *rn;

	rn = topology_alloc_node(aladdr);
	if (!rn)
		return -1;

	rn->probed = 1;
	list_add_tail(&rn->list, &priv->network->probelist);
	priv->network->num_nodes++;
	return 0;
}

int topology_net_add_nodes(struct topology_private *priv, struct node *p)
{
	struct net *network = priv->network;
	struct node *e, *n;
	int num_nodes = network->num_nodes;
	int probed = 0;

	list_for_each_entry(e, &p->nbrlist, list) {
		list_for_each_entry(n, &network->probelist, list) {
			if (!memcmp(e->macaddr, n->macaddr, 6)) {
				probed = 1;
				break;
			}
		}

		if (!probed) {
			struct node *q = topology_alloc_node(e->macaddr);

			if (q) {
				topology_alloc_getter(priv, q);
				list_add_tail(&q->list, &network->probelist);
				network->num_nodes++;
			}
		}
	}

	if (num_nodes != network->num_nodes)
		return 1;

	return 0;
}

int topology_probe_nodes(void *arg, const char *ifname)
{
	struct topology_private *p = (struct topology_private *)arg;
	struct node *n = NULL;
	int ret = 0;

	list_for_each_entry(n, &p->network->probelist, list) {
		if (!n->probed) {
			ret |= topology_sched_getter(p, n, CMDU_TYPE_TOPOLOGY_QUERY, 1000);
		}
	}

	return ret;
}

int topology_update_nbrlist_for_node(struct node *n, uint8_t *n_ifmacaddr,
				     uint8_t *macaddrs, int num)
{
	struct node *d, *tmp;
	int i;

	list_for_each_entry_safe(d, tmp, &n->nbrlist, list) {
		if (!memcmp(d->local_ifmacaddr, n_ifmacaddr, 6)) {
			list_del(&d->list);
			free(d);
			n->num_neighbor--;
		}
	}

	for (i = 0; i < num; i++) {
		struct node *e = topology_alloc_node(&macaddrs[i*6]);
		if (!e) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		memcpy(e->local_ifmacaddr, n_ifmacaddr, 6);
		list_add_tail(&e->list, &n->nbrlist);
		n->num_neighbor++;
	}

	/* print_list("nbrlist", &n->nbrlist); */
	return 0;
}

int topology_process_cmdu(struct topology_private *priv, struct cmdu_buff *cmdu)
{
	struct tlv_policy pol[] = {
		[0] = { .type = TLV_TYPE_DEVICE_INFORMATION_TYPE, .present = TLV_PRESENT_ONE },
		[1] = { .type = TLV_TYPE_NEIGHBOR_DEVICE_LIST, .present = TLV_PRESENT_OPTIONAL_MORE },
	};
	struct tlv_device_info *devinfo;
	uint8_t aladdr[6] = {0};
	struct tlv *tv[2][16];
	struct node *e;
	int ret;


	/* fprintf(stderr, "%s: rx-ifname = '%s'\n", __func__, cmdu->dev_ifname); */
	ret = cmdu_parse_tlvs(cmdu, tv, pol, 2);
	if (ret)
		return -1;

	if (!tv[0][0]) {
		fprintf(stderr, "Error! missing TLV DEVICE_INFORMATION_TYPE\n");
		return -1;
	}

	devinfo = (struct tlv_device_info *)tv[0][0]->data;
	if (hwaddr_is_zero(devinfo->aladdr))
		return -1;

	if (hwaddr_is_zero(devinfo->aladdr)) {
		fprintf(stderr, "%s: Discard topology response from aladdr = 00:00..\n", __func__);
		return -1;
	}

	if (hwaddr_equal(priv->alid, devinfo->aladdr)) {
		fprintf(stderr, "%s: Ignore topology response from self\n", __func__);
		return 0;
	}

	memcpy(aladdr, devinfo->aladdr, 6);
	e = topology_lookup_node(aladdr, &priv->network->probelist);
	if (e) {
		e->rbitmap |= TOPOLOGY_RESPONSE;
	} else {
		e = topology_alloc_node(aladdr);
		if (!e) {
			fprintf(stderr, "%s: -ENOMEM\n", __func__);
			return -1;
		}

		topology_alloc_getter(priv, e);
		list_add_tail(&e->list, &priv->network->probelist);
		priv->network->num_nodes++;
	}

	if (tv[1][0]) {
		int num = 0;

		while (tv[1][num]) {
			struct tlv *t = tv[1][num];
			struct tlv_1905neighbor *nbr = (struct tlv_1905neighbor *)t->data;
			uint8_t nbr_ifmacaddr[6] = {0};
			uint16_t rlen = tlv_length(t);
			uint8_t nbrlist[rlen];
			int n = 0;


			memcpy(nbr_ifmacaddr, nbr->local_macaddr, 6);
			rlen -= 6;

			memset(nbrlist, 0, rlen);
			while (rlen >= sizeof(struct i1905_neighbor)) {
				memcpy(&nbrlist[n * 6], nbr->nbr[n].aladdr, 6);
				rlen -= sizeof(struct i1905_neighbor);
				n++;
			}

			/* update nbrlist of aladdr reachable through
			 * local_macaddr
			 */
			ret = topology_update_nbrlist_for_node(e,
							       nbr_ifmacaddr,
							       nbrlist,
							       n);
			num++;
		}
	}


	/* mark this neighbor as probed */
	e->probed = 1;
	priv->network->run = topology_net_add_nodes(priv, e);

	if (priv->network->run)
		ret = topology_probe_nodes(priv, cmdu->dev_ifname);

	return ret;
}

void refresh_timer_cb(atimer_t *t)
{
	struct topology_private *p = container_of(t, struct topology_private, t);

	topology_probe_nodes(p, NULL);
	timer_set(t, 600000);
}

int topology_recv_cmdu(void *priv, struct cmdu_buff *frm)
{
	struct topology_private *p = (struct topology_private *)priv;

	if (!p->ctx || !frm)
		return -1;

	if (!p->paused)
		topology_process_cmdu(p, frm);

	return CMDU_OK;
}

int topology_start(void *priv)
{
	struct topology_private *p = (struct topology_private *)priv;

	p->paused = 0;
	timer_set(&p->t, 65000);

	return 0;
}

int topology_stop(void *priv)
{
	struct topology_private *p = (struct topology_private *)priv;

	timer_del(&p->t);
	p->paused = 1;

	return 0;
}

int topology_event_cb(void *priv, const char *ev, size_t len)
{
	struct topology_private *p = (struct topology_private *)priv;
	const struct blobmsg_policy pol[2] = {
		{ .name = "nbr_ieee1905id", .type = BLOBMSG_TYPE_STRING },
		{ .name = "is1905", .type = BLOBMSG_TYPE_INT32 },
	};
	struct node *nbr, *tmp2;
	struct node *n, *tmp1;
	char data[512] = {0};
	char type[32] = {0};
	char macstr[18] = {0};
	uint8_t nbr_macaddr[6] = {0};
	struct blob_attr *tb[2];
	struct blob_buf b;
	int ret;


	if (sscanf(ev, "%31s '%511[^\n]'", type, data) != 2)
		return -1;

	if (!strstr(type, "ieee1905.neighbor."))
		return 0;

#if 0
	//struct json_object *jmsg, *nbr_macstr;

	jmsg = json_tokener_parse(data);
	if (!jmsg)
		return -1;

	ret = json_object_object_get_ex(jmsg, "nbr_ieee1905id" &nbr_macstr);
	if (!ret || !nbr_macstr || !json_object_is_type(nbr_macstr, json_type_string)) {
		json_object_put(jmsg);
		return -1;
	}

	macstr = json_object_get_string(nbr_macstr);
	if (!hwaddr_aton(macstr, nbr_macaddr)) {
		json_object_put(jmsg);
		return -1;
	}
#endif
	memset(&b, 0, sizeof(b));
	blobmsg_buf_init(&b);
	if (!blobmsg_add_json_from_string(&b, data)) {
		fprintf(stderr, "Failed to parse event: %s\n", ev);
		blob_buf_free(&b);
		return -1;
	}

	ret = blobmsg_parse(pol, 2, tb, blob_data(b.head), blob_len(b.head));
	if (ret) {
		blob_buf_free(&b);
		return -1;
	}

	if (tb[0]) {
		strncpy(macstr, blobmsg_data(tb[0]), sizeof(macstr)-1);
		if (hwaddr_aton(macstr, nbr_macaddr) == NULL) {
			blob_buf_free(&b);
			return -1;
		}
	}
	blob_buf_free(&b);

	list_for_each_entry_safe(n, tmp1, &p->network->probelist, list) {
		list_for_each_entry_safe(nbr, tmp2, &n->nbrlist, list) {
			/* remove nbr from nbrlist of all nodes */
			if (!memcmp(nbr->macaddr, nbr_macaddr, 6)) {
				list_del(&nbr->list);
				topology_free_node(nbr);
				n->num_neighbor--;
			}
		}

		/* remove nbr from network */
		if (!memcmp(n->macaddr, nbr_macaddr, 6)) {
			list_del(&n->list);
			topology_free_getter(n);
			topology_free_node(n);
			p->network->num_nodes--;
		}
	}

	return 0;
}

struct i1905_cmdu_extension i1905_topology_sub[] = {
	{ .type = CMDU_TYPE_TOPOLOGY_RESPONSE, .policy = EXTMODULE_CMDU_OVERRIDE },
};

extern struct i1905_extmodule topology;
struct i1905_extmodule topology = {
	.id = "\x10\x20\x30\x40",
	.name = "topology",
	.init = topology_init,
	.exit = topology_exit,
	.start = topology_start,
	.stop = topology_stop,
	.ext = i1905_topology_sub,
	.num_ext = sizeof(i1905_topology_sub)/sizeof(i1905_topology_sub[0]),
	.process_cmdu = topology_recv_cmdu,
	.event_cb = topology_event_cb,
};

int topology_show(struct ubus_context *ctx, struct ubus_object *obj,
			struct ubus_request_data *req, const char *method,
			struct blob_attr *msg)
{
	struct topology_private *p = container_of(obj, struct topology_private, obj);
	struct blob_buf bb = {0};
	struct node *nbr, *n;
	void *a, *aa, *aaa, *aaaa;


	memset(&bb, 0, sizeof(bb));
	blob_buf_init(&bb, 0);

	blobmsg_add_u32(&bb, "num_nodes", p->network->num_nodes);
	a = blobmsg_open_array(&bb, "nodes");
	list_for_each_entry(n, &p->network->probelist, list) {
		char n_macstr[18] = {0};
		char nbr_macstr[18] = {0};

		aa = blobmsg_open_table(&bb, "");
		hwaddr_ntoa(n->macaddr, n_macstr);
		blobmsg_add_string(&bb, "macaddress", n_macstr);
		blobmsg_add_u32(&bb, "num_neighbors", n->num_neighbor);

		aaa = blobmsg_open_array(&bb, "neighbors");
		list_for_each_entry(nbr, &n->nbrlist, list) {
			char nbr_lifmacstr[18] = {0};

			aaaa = blobmsg_open_table(&bb, "");
			hwaddr_ntoa(nbr->macaddr, nbr_macstr);
			hwaddr_ntoa(nbr->local_ifmacaddr, nbr_lifmacstr);

			blobmsg_add_string(&bb, "macaddress", nbr_macstr);
			blobmsg_add_string(&bb, "via", nbr_lifmacstr);
			blobmsg_close_table(&bb, aaaa);
		}
		blobmsg_close_array(&bb, aaa);
		blobmsg_close_table(&bb, aa);
	}
	blobmsg_close_array(&bb, a);

	ubus_send_reply(ctx, req, bb.head);
	blob_buf_free(&bb);

	return 0;
}

int topology_publish_object(void *priv, const char *objname)
{
	struct ubus_object *obj;
	struct ubus_object_type *obj_type;
	struct ubus_method *obj_methods;
	struct ubus_method m[1] = {
		UBUS_METHOD_NOARG("show", topology_show),
	};
	int num_methods = ARRAY_SIZE(m);
	struct topology_private *p = (struct topology_private *)priv;
	int ret;


	obj = &p->obj;
	memset(obj, 0, sizeof(*obj));
	obj_type = calloc(1, sizeof(struct ubus_object_type));
	if (!obj_type)
		return -1;

	obj_methods = calloc(num_methods, sizeof(struct ubus_method));
	if (!obj_methods) {
		free(obj_type);
		return -1;
	}

	obj->name = strdup(objname);
	memcpy(obj_methods, m, num_methods * sizeof(struct ubus_method));
	obj->methods = obj_methods;
	obj->n_methods = num_methods;

	obj_type->name = obj->name;
	obj_type->n_methods = obj->n_methods;
	obj_type->methods = obj->methods;
	obj->type = obj_type;

	ret = ubus_add_object(p->ctx, obj);
	if (ret) {
		fprintf(stderr, "Failed to add '%s' (err = %s)\n",
			objname, ubus_strerror(ret));

		free(obj_methods);
		free(obj_type);

		return ret;
	}

	fprintf(stderr, "Added UBUS object '%s'\n", objname);

	return 0;
}

void topology_remove_object(void *priv)
{
	struct topology_private *p = (struct topology_private *)priv;

	if (p && p->ctx) {
		if (p->obj.id != -1) {
			ubus_remove_object(p->ctx, &p->obj);
			free(p->obj.type);
			free((void *)p->obj.methods);
			free((void *)p->obj.name);
		}
	}
}

int topology_init(void **priv, struct i1905_context *ieee1905)
{
	struct topology_private *p;
	uint8_t aladdr[6] = {0};
	int ret;


	p = calloc(1, sizeof(struct topology_private));
	if (!p)
		return -1;

	*priv = p;
	p->module = &topology;
	if (ieee1905) {
		p->ctx = ieee1905->bus;
		memcpy(&p->ieee1905, ieee1905, sizeof(struct i1905_context));
	}

	timer_init(&p->t, refresh_timer_cb);
	ret = ieee1905_get_alid(ieee1905, aladdr);
	if (ret)
		return -1;

	fprintf(stderr, "%s: 1905 ALID: " MACFMT "\n", __func__, MAC2STR(aladdr));
	p->network = topology_alloc_net();
	if (!p->network)
		return -1;

	topology_alloc_root_node(p, aladdr);
	topology_publish_object(p, IEEE1905_OBJECT_TOPOLOGY);

	return 0;
}

static int topology_exit(void *priv)
{
	struct topology_private *p = (struct topology_private *)priv;

	if (p) {
		topology_remove_object(p);
		free(p);
	}

	return 0;
}
