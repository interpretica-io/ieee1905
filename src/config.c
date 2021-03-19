/*
 * config.c - IEEE-1905 config handling.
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

		if (strstr(val, "5"))
			cfg->registrar |= BIT(I1905_CONFIG_REGISTRAR_5G);

		if (strstr(val, "2"))
			cfg->registrar |= BIT(I1905_CONFIG_REGISTRAR_2G);

		if (strstr(val, "60"))
			cfg->registrar |= BIT(I1905_CONFIG_REGISTRAR_60G);
	}


	if (tb[I1905_EXTENSION]) {
		const char *val = tb[I1905_EXTENSION]->v.string;

		cfg->extensions = atoi(val) == 1 ? true : false;
	}


	return 0;
}

static int i1905_config_get_ap(struct i1905_config *cfg, struct uci_section *s)
{
	enum {
		I1905_AP_BAND,
		I1905_AP_SSID,
		I1905_AP_ENCRYPTION,
		I1905_AP_KEY,
		NUM_I1905_AP_ATTRS,
	};
	const struct uci_parse_option opts[] = {
		{ .name = "band", .type = UCI_TYPE_STRING },
		{ .name = "ssid", .type = UCI_TYPE_STRING },
		{ .name = "encryption", .type = UCI_TYPE_STRING },
		{ .name = "key", .type = UCI_TYPE_STRING },
	};
	struct uci_option *tb[NUM_I1905_AP_ATTRS];
	struct i1905_registrar_config *ap;



	uci_parse_section(s, opts, NUM_I1905_AP_ATTRS, tb);

	if (!tb[I1905_AP_BAND] || !tb[I1905_AP_SSID]) {
		fprintf(stderr, "Invalid ap config section!"
				"'band' or 'ssid' missing\n");
		return -1;
	}

	ap = calloc(1, sizeof(*ap));
	if (!ap) {
		fprintf(stderr, "-ENOMEM\n");
		return -1;
	}

	if (tb[I1905_AP_BAND]) {
		const char *val = tb[I1905_AP_BAND]->v.string;

		switch (atoi(val)) {
		case 2:
			ap->band = I1905_CONFIG_REGISTRAR_2G;
			break;
		case 5:
			ap->band = I1905_CONFIG_REGISTRAR_5G;
			break;
		case 60:
			ap->band = I1905_CONFIG_REGISTRAR_60G;
			break;
		default:
			free(ap);
			fprintf(stderr, "Invalid ap band in config\n");
			return -1;
		}
	}

	if (tb[I1905_AP_SSID]) {
		ap->ssidlen = strlen(tb[I1905_AP_SSID]->v.string);
		memcpy(ap->ssid, tb[I1905_AP_SSID]->v.string, ap->ssidlen);
	}


	if (tb[I1905_AP_ENCRYPTION]) {
		const char *val = tb[I1905_AP_ENCRYPTION]->v.string;

		if (strstr(val, "psk2")) {
			ap->encryption = 0x0020;  /* WPS_AUTH_WPA2PSK */
		} else {
			free(ap);
			fprintf(stderr, "Unsupported ap encryption in config\n");
			return -1;
		}
	}

	if (tb[I1905_AP_KEY]) {
		const char *val = tb[I1905_AP_KEY]->v.string;

		ap->keylen = strlen(val);
		if (ap->keylen == 0 || ap->keylen > 64) {
			free(ap);
			fprintf(stderr, "Invalid ap keylen in config\n");
			return -1;
		}
		memcpy(ap->key, val, ap->keylen);
	}

	list_add_tail(&ap->list, &cfg->reglist);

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
	struct i1905_iface_config *ifcfg = NULL;


	uci_parse_section(s, opts, NUM_IFACE_ATTRS, tb);


	if (tb[I1905_IFACE_NAME]) {
		const char *val = tb[I1905_IFACE_NAME]->v.string;

		ifcfg = i1905_config_alloc_iface(val);
		if (ifcfg)
			list_add_tail(&ifcfg->list, &cfg->iflist);
	}

	if (ifcfg && tb[I1905_IFACE_TYPE]) {
		const char *val = tb[I1905_IFACE_TYPE]->v.string;

		if (!strncmp(val, "bridge", 6))
			ifcfg->is_bridge = true;
	}

	return 0;
}

int i1905_reconfig(struct i1905_config *cfg, const char *path, const char *file)
{
	struct uci_context *ctx;
	struct uci_package *pkg;
	struct uci_element *e;

	ctx = uci_alloc_context();
	if (!ctx)
		return -1;

	fprintf(stderr, "config path: %s  file: %s\n", path, file);

	if (path)
		uci_set_confdir(ctx, path);

	if (uci_load(ctx, file, &pkg)) {
		uci_free_context(ctx);
		return -1;
	}

	uci_foreach_element(&pkg->sections, e) {
		struct uci_section *s = uci_to_section(e);

		if (!strcmp(s->type, "ieee1905"))
			i1905_config_get_base(cfg, s);
		else if (!strcmp(s->type, "al-iface"))
			i1905_config_get_aliface(cfg, s);
		else if (!strcmp(s->type, "ap"))
			i1905_config_get_ap(cfg, s);
	}

	uci_free_context(ctx);
	return 0;
}

int i1905_config_defaults(struct i1905_config *cfg)
{
	cfg->registrar = 0;

	INIT_LIST_HEAD(&cfg->iflist);
	INIT_LIST_HEAD(&cfg->extlist);
	INIT_LIST_HEAD(&cfg->reglist);

	return 0;
}

int i1905_dump_config(struct i1905_config *cfg)
{
	struct i1905_registrar_config *reg;
	struct i1905_iface_config *ifcfg;
	uint8_t etoband[] = { 2, 5, 60 };

	if (!cfg)
		return -1;

	fprintf(stderr, "Configuration\n");
	fprintf(stderr, "---\n");
	fprintf(stderr, " Enabled: %d\n", cfg->enabled);
	fprintf(stderr, " AL macaddress: " MACFMT"\n", MAC2STR(cfg->macaddr));
	fprintf(stderr, " Interfaces\n");
	list_for_each_entry(ifcfg, &cfg->iflist, list) {
		fprintf(stderr, "   ifname: %s %s\n", ifcfg->ifname,
			ifcfg->is_bridge ? "(bridge)" : "");
	}

	fprintf(stderr, " Role: %s\n", cfg->registrar ? "Registrar" : "Non-Registrar");
	if (cfg->registrar) {
		list_for_each_entry(reg, &cfg->reglist, list) {
			if (reg->band < 0 || reg->band > I1905_CONFIG_REGISTRAR_60G)
				continue;

			fprintf(stderr, "    Freq band   : %d GHz\n", etoband[reg->band]);
			fprintf(stderr, "    AP-creds\n");
			fprintf(stderr, "      Ssid      : %s\n", reg->ssid);
			fprintf(stderr, "      Encryption: 0x%x\n", reg->encryption);
		}
	}
	fprintf(stderr, "---\n");

	return 0;
}

