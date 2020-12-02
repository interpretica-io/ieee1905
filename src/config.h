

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


struct i1905_config {
	struct ubus_context *uctx;
	bool enabled;
	bool registrar_2g;
	bool registrar_5g;
	bool extensions;		/* allow extensions ? */
	struct list_head extlist;	/* list of i1905_extension_config */
	uint8_t macaddr[6];		/* AL macaddress */
	struct list_head iflist;	/* list of i1905_iface_config */
};



int i1905_reconfig(struct i1905_config *cfg, const char *conffile);
int i1905_config_defaults(struct i1905_config *cfg);
int i1905_dump_config(struct i1905_config *cfg);


#endif /* CONFIG_H */
