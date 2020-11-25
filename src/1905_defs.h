/*
 * 1905_defs.h - 1905 definitions
 *
 */

#ifndef _1905_CDMUS_H_
#define _1905_CDMUS_H_

#include <stdint.h>
#include <stdbool.h>
#include <linux/types.h>


#define CMDU_TYPE_TOPOLOGY_DISCOVERY               0x0000
#define CMDU_TYPE_TOPOLOGY_NOTIFICATION            0x0001
#define CMDU_TYPE_TOPOLOGY_QUERY                   0x0002
#define CMDU_TYPE_TOPOLOGY_RESPONSE                0x0003
#define CMDU_TYPE_VENDOR_SPECIFIC                  0x0004
#define CMDU_TYPE_LINK_METRIC_QUERY                0x0005
#define CMDU_TYPE_LINK_METRIC_RESPONSE             0x0006
#define CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH      0x0007
#define CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE    0x0008
#define CMDU_TYPE_AP_AUTOCONFIGURATION_WSC         0x0009
#define CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW       0x000a
#define CMDU_TYPE_PUSH_BUTTON_EVENT_NOTIFICATION   0x000b
#define CMDU_TYPE_PUSH_BUTTON_JOIN_NOTIFICATION    0x000c
#define CMDU_TYPE_HIGHER_LAYER_QUERY               0x000d
#define CMDU_TYPE_HIGHER_LAYER_RESPONSE            0x000e
#define CMDU_TYPE_INTERFACE_POWER_CHANGE_REQUEST   0x000f
#define CMDU_TYPE_INTERFACE_POWER_CHANGE_RESPONSE  0x0010
#define CMDU_TYPE_GENERIC_PHY_QUERY                0x0011
#define CMDU_TYPE_GENERIC_PHY_RESPONSE             0x0012
#define LAST_1905_CMDU                             CMDU_TYPE_GENERIC_PHY_RESPONSE

#define CMDU_TYPE_MAX	LAST_1905_CMDU

#define CMDU_MESSAGE_VERSION_1905_1_2013	0x00


#if 0
struct cmdu_cstruct *parse_1905_CMDU_from_packets(uint8_t **packet_streams);

uint8_t **forge_1905_CMDU_from_structure(struct cmdu_cstruct *memory_structure, uint16_t **lens);

bool get_cmdu_header_from_packet(uint8_t *stream, uint16_t *mid,
					 uint8_t *fragment_id, uint8_t *last_fragment_indicator);

void free_1905_CMDU_structure(struct cmdu_cstruct *memory_structure);
void free_tlv_list_CMDU_structure(struct cmdu_cstruct *memory_structure);
void free_tlv_internal_list_CMDU_structure(struct cmdu_cstruct *memory_structure);

void free_1905_CMDU_packets(uint8_t **packet_streams);

uint8_t compare_1905_CMDU_structures(struct cmdu_cstruct *memory_structure_1, struct cmdu_cstruct *memory_structure_2);

char *convert_1905_CMDU_type_to_string(uint16_t cmdu_type);
uint8_t **forge_1905_TLVs_from_CMDU(struct cmdu_cstruct *cmdu, uint16_t **lens, uint8_t *total_tlvs);
uint16_t get_tlv_packet_len(uint8_t *tlv_stream);
uint8_t **prepare_cmdu_packets_from_cmdu_stream(struct cmdu_stream *memory_structure, uint16_t **lens);
uint8_t count_tlv_present_instream(uint8_t *tlv_stream, uint16_t stream_len);
void free_cmdu_cstream(struct cmdu_stream *cstream);
struct cmdu_cstruct *convert_stream_to_cstruct(struct cmdu_stream *cstream);
struct cmdu_stream *convert_cmdu_cstruct_to_stream(struct cmdu_cstruct *cmdu);
struct cmdu_stream *convert_packet_to_tlv_streams(uint8_t *packet, uint16_t plen);

void ieee1905_free_cmdu(struct cmdu_cstruct *cmdu);

uint8_t count_tlv_present_instream_unsafe(uint8_t *tlv_stream);

struct cmdu_cstruct *ieee1905_build_cmdu(uint16_t type, uint16_t mid,
					 uint8_t relay, uint8_t *tlvs);

#endif

#endif
