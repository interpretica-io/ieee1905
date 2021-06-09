/*
 * map_module.h - header file for westside interface to map client applications.
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * See LICENSE file for license related information.
 *
 */

#ifndef MAP_MODULE_H
#define MAP_MODULE_H



typedef uint32_t mapmodule_object_t;

struct map_module {
	mapmodule_object_t id;
	uint8_t cmdu_mask[16];
	char process_cmdu_funcname[64];
};


int map_prepare_cmdu_mask(uint8_t mask[], ...);
const char *map_cmdu_type2str(uint16_t type);
const char *map_tlv_type2str(uint8_t type);

#endif /* MAP_MODULE_H */
