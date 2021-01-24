#ifndef MAP_MODULE_H
#define MAP_MODULE_H



typedef uint32_t mapmodule_object_t;

struct map_module {
	mapmodule_object_t id;
	uint16_t cbitmap[64];
	char process_cmdu_funcname[64];
};


#endif /* MAP_MODULE_H */
