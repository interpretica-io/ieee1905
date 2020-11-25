
#ifndef I1905_EXTENSION_H
#define I1905_EXTENSION_H


#include <stdint.h>
#include <libubox/list.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	EXTMODULE_START,
	EXTMODULE_STOP,
	EXTMODULE_FUNC_NUM,
};

typedef int (*extmodule_init_t)(void **priv, void *cfg);
typedef int (*extmodule_exit_t)(void *priv);
typedef int (*extmodule_func_t)(void *priv);

struct i1905_extmodule {
	char name[128];
	uint8_t id[16];
	void *priv;
	extmodule_init_t init;
	extmodule_exit_t exit;
	extmodule_func_t ops[EXTMODULE_FUNC_NUM];
	void *handle;
	struct list_head list;
};

#ifdef __cplusplus
}
#endif

#endif /* I1905_EXTENSION_H */
