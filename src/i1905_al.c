


int i1905_dm_update_interface_self(struct i1905_interface *iface)
{

	return 0;
}


int i1905_dm_refresh_self(struct i1905_private *p)
{
	struct i1905_interface *iface;


	list_for_each_entry(iface, &p->dm.self.iflist, list) {
		i1905_dm_update_interface_self(iface);
	}

	return 0;
}

