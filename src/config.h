

#ifndef CONFIG_H
#define CONFIG_H


struct i1905_extension_config {
	char name[32];
	struct list_head ovrrlist;
	struct list_head newlist;
	struct list_head list;
};

struct i1905_iface_config {
	char ifname[16];
	bool is_bridge;			/* whether a bridged interface */
	struct list_head list;
};

enum i1905_apband_config {
	I1905_CONFIG_REGISTRAR_NONE,
	I1905_CONFIG_REGISTRAR_2G   = 1 << 0,
	I1905_CONFIG_REGISTRAR_5G   = 1 << 1,
	I1905_CONFIG_REGISTRAR_60G  = 1 << 2,
};

struct i1905_registrar_config {
	enum i1905_apband_config band;
	size_t ssidlen;
	uint8_t ssid[32];
	uint32_t encryption;
	size_t keylen;
	uint8_t key[64];
	struct list_head list;
};

struct i1905_config {
	struct ubus_context *uctx;
	bool enabled;
	uint32_t registrar;		/* bitmap of I1905_CONFIG_REGISTRAR_* */
	bool extensions;		/* allow extensions ? */
	struct list_head extlist;	/* list of i1905_extension_config */
	uint8_t macaddr[6];		/* AL macaddress */
	struct list_head iflist;	/* list of i1905_iface_config */
	struct list_head reglist;	/* list of i1905_registrar_config */
};



int i1905_reconfig(struct i1905_config *cfg, const char *conffile);
int i1905_config_defaults(struct i1905_config *cfg);
int i1905_dump_config(struct i1905_config *cfg);


#endif /* CONFIG_H */
