

#ifndef I1905_H
#define I1905_H




#define OBJECT_INVALID	((uint32_t)-1)

struct i1905_private {
	struct i1905_config cfg;
	atimer_t hbtimer;
	atimer_t topotimer;
	struct list_head extlist;
	struct list_head iflist;
	struct i1905_dm dm;

	struct ubus_context *ctx;
	struct ubus_object obj;
};


struct i1905_interface_private {
	int sock_1905;
	int sock_lldp;
	uint32_t flags;
	struct uloop_fd uloop_1905;
	struct uloop_fd uloop_lldp;
	struct cmdu_queue rxqueue;
	struct worker rxwork;
	struct cmdu_ackq txack_q;

	void *iface;	/* points to i1905_interface */
	struct ubus_object obj;
	struct ubus_object_type obj_type;
};


static inline void *i1905_interface_priv(struct i1905_interface_private *p)
{
	return p->iface;
}


#if 0
i1905_register_extension();
i1905_unregister_extension();
#endif

extern int i1905_init(void **priv, void *config);
extern int i1905_exit(void *priv);
extern int i1905_start();
extern int i1905_stop(struct i1905_private *p);
extern int i1905_reconfig(struct i1905_config *cfg, const char *conffile);

extern int i1905_cmdu_tx(struct i1905_interface_private *ifp,
			 uint8_t *dst, uint8_t *src, uint16_t type,
			 uint16_t *mid, uint8_t *data, int datalen);


extern int i1905_process_cmdu(struct i1905_interface_private *pif,
			      struct cmdu_buff *rxf);


extern int i1905_publish_object(struct i1905_private *p, const char *objname);
extern int i1905_remove_object(struct i1905_private *p);


extern struct i1905_extmodule *i1905_load_extmodule(const char *name);

extern struct i1905_dm *i1905_dm_get();
extern int i1905_dm_init(struct i1905_dm *dm);
extern int i1905_dm_free(struct i1905_dm *dm);

extern int i1905_dm_neighbor_discovered(struct i1905_interface *iface,
					uint8_t *aladdr, uint8_t *macaddr);


extern int i1905_dm_neighbor_changed(struct i1905_interface *iface,
				     uint8_t *aladdr);

extern int i1905_dm_neighbor_update(struct i1905_interface *iface,
				    uint8_t *aladdr, struct tlv *t);

#endif /* I1905_H */
