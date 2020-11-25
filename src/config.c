

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/socket.h>

#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>
#include <uci.h>

#include <easy/easy.h>

#include "util.h"
#include "config.h"



static int i1905_config_get_base(struct i1905_config *cfg, struct uci_section *s)
{
	enum {
		I1905_ENABLED,
		I1905_MACADDRESS,
		I1905_REGISTRAR,
		I1905_EXTENSION,
		NUM_I1905_ATTRS,
	};
	const struct uci_parse_option opts[] = {
		{ .name = "enabled", .type = UCI_TYPE_STRING },
		{ .name = "macaddress", .type = UCI_TYPE_STRING },
		{ .name = "registrar", .type = UCI_TYPE_STRING },
		{ .name = "extension", .type = UCI_TYPE_STRING },
	};
	struct uci_option *tb[NUM_I1905_ATTRS];


	uci_parse_section(s, opts, NUM_I1905_ATTRS, tb);

	if (tb[I1905_ENABLED]) {
		const char *val = tb[I1905_ENABLED]->v.string;

		cfg->enabled = atoi(val) == 1 ? true : false;
	}


	if (tb[I1905_MACADDRESS]) {
		const char *val = tb[I1905_MACADDRESS]->v.string;

		hwaddr_aton(val, cfg->macaddr);
	} else {
		/* generate random al-addr */
		get_random_bytes(6, cfg->macaddr);
		cfg->macaddr[0] &= 0xfe;
		cfg->macaddr[0] |= 0x02;

		fprintf(stderr, "%s: random al-addr = " MACFMT "\n",
			__func__, MAC2STR(cfg->macaddr));
	}


	if (tb[I1905_REGISTRAR]) {
		const char *val = tb[I1905_REGISTRAR]->v.string;

		cfg->registrar_5g = !strstr(val, "5") ? false : true;
		cfg->registrar_2g = !strstr(val, "2") ? false : true;
	}


	if (tb[I1905_EXTENSION]) {
		const char *val = tb[I1905_EXTENSION]->v.string;

		cfg->extensions = atoi(val) == 1 ? true : false;
	}


	return 0;
}

static struct i1905_iface_config *i1905_config_alloc_iface(const char *name)
{
	struct i1905_iface_config *n;

	n = calloc(1, sizeof(*n));
	if (n) {
		fprintf(stderr, "%s: name = %s\n", __func__, name);
		strncpy(n->ifname, name, 15);
	}

	return n;
}

static void i1905_config_free_iface(struct i1905_iface_config *ifcfg)
{
	if (ifcfg) {
		list_del(&ifcfg->list);
		free(ifcfg);
	}
}

static int i1905_config_get_aliface(struct i1905_config *cfg,
				    struct uci_section *s)
{
	enum {
		I1905_IFACE_NAME,
		I1905_IFACE_TYPE,
		NUM_IFACE_ATTRS,
	};
	const struct uci_parse_option opts[] = {
		{ .name = "ifname", .type = UCI_TYPE_STRING },
		{ .name = "type", .type = UCI_TYPE_STRING },
	};
	struct uci_option *tb[NUM_IFACE_ATTRS];


	uci_parse_section(s, opts, NUM_IFACE_ATTRS, tb);

	if (tb[I1905_IFACE_NAME]) {
		const char *val = tb[I1905_IFACE_NAME]->v.string;

		if (!if_isbridge(val)) {
			struct i1905_iface_config *ifcfg =
					i1905_config_alloc_iface(val);

			if (ifcfg)
				list_add_tail(&ifcfg->list, &cfg->iflist);
		} else {
			char ifnames[32][16] = {0};
			int n = 32;
			int ret;
			int i;

			ret = br_get_iflist(val, &n, ifnames);
			if (ret)
				return -1;

			fprintf(stderr, "%s: bridge: num-ports = %d\n", __func__, n);
			for (i = 0; i < n; i++) {
				struct i1905_iface_config *ifcfg =
					i1905_config_alloc_iface(ifnames[i]);

				if (ifcfg)
					list_add_tail(&ifcfg->list, &cfg->iflist);
			}
		}
	}

	return 0;
}

int i1905_reconfig(struct i1905_config *cfg, const char *conffile)
{
	struct uci_context *ctx;
	struct uci_package *pkg;
	struct uci_element *e;

	ctx = uci_alloc_context();
	if (!ctx)
		return -1;

	if (conffile)
		uci_set_confdir(ctx, conffile);

	if (uci_load(ctx, "ieee1905", &pkg)) {
		uci_free_context(ctx);
		return -1;
	}

	uci_foreach_element(&pkg->sections, e) {
		struct uci_section *s = uci_to_section(e);

		if (!strcmp(s->type, "ieee1905"))
			i1905_config_get_base(cfg, s);
		else if (!strcmp(s->type, "al-iface"))
			i1905_config_get_aliface(cfg, s);
	}

	uci_free_context(ctx);
	return 0;
}

int i1905_config_defaults(struct i1905_config *cfg)
{
	cfg->registrar_2g = true;
	cfg->registrar_5g = true;

	INIT_LIST_HEAD(&cfg->iflist);
	INIT_LIST_HEAD(&cfg->extlist);

	return 0;
}

int i1905_dump_config(struct i1905_config *cfg)
{

	//TODO

	return 0;
}

