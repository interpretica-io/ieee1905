

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#include "util.h"
#include "bufutil.h"
//#include "1905_defs.h"
#include "1905_tlvs.h"
#include "cmdu.h"


struct tlv *tlv_alloc(uint16_t datalen)
{
	struct tlv *n = calloc(1, sizeof(*n) + datalen);

	return n;
}

void tlv_zero(struct tlv *t)
{
	if (t)
		memset(t, 0, t->len + sizeof(*t));
}

void tlv_free_linear(struct tlv *t)
{
	if (t)
		free(t);
}

int tlv_ok(struct tlv *t, int rem)
{
	uint16_t l = buf_get_be16(&((uint8_t *)t)[1]);
	if (rem >= sizeof(struct tlv) && l <= rem - 3)
		return 1;

	return 0;
}

struct tlv *tlv_next(struct tlv *t, int *rem)
{
	uint16_t l = buf_get_be16(&((uint8_t *)t)[1]);

	*rem -= (l + 3);
	return (struct tlv *)((uint8_t *)t + l + 3);
}

uint16_t tlv_length(struct tlv *t)
{
	return buf_get_be16(&((uint8_t *)t)[1]);
}

uint16_t tlv_total_length(struct tlv *t)
{
	return tlv_length(t) + 3;
}


uint16_t g_mid;

uint16_t cmdu_init_mid(void)
{
	uint8_t b[2];

	get_random_bytes(2, b);
	g_mid = *(uint16_t *)b;

	return (g_mid == 0) ? g_mid = 1 : g_mid; 
}


uint16_t cmdu_get_next_mid(void)
{
	return (g_mid % 0xffff == 0) ? g_mid += 2: g_mid++;
}

int is_cmdu_type_valid(uint16_t type)
{
	return (type >= CMDU_TYPE_TOPOLOGY_DISCOVERY &&
		type <= CMDU_TYPE_MAX);
}

int cmdu_should_relay(uint16_t type)
{
	return (type == CMDU_TYPE_TOPOLOGY_NOTIFICATION ||
		type == CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH ||
		type == CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW ||
		type == CMDU_TYPE_PUSH_BUTTON_EVENT_NOTIFICATION ||
		type == CMDU_TYPE_PUSH_BUTTON_JOIN_NOTIFICATION);
}

int is_cmdu_type_response(uint16_t type)
{
	return (type == CMDU_TYPE_TOPOLOGY_RESPONSE ||
		type == CMDU_TYPE_LINK_METRIC_RESPONSE ||
		type == CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE ||
		type == CMDU_TYPE_HIGHER_LAYER_RESPONSE ||
		type == CMDU_TYPE_INTERFACE_POWER_CHANGE_RESPONSE);
}

uint16_t cmdu_expect_response(uint16_t req_type)
{
	switch (req_type) {
		case CMDU_TYPE_TOPOLOGY_QUERY:
			return CMDU_TYPE_TOPOLOGY_RESPONSE;
		case CMDU_TYPE_LINK_METRIC_QUERY:
			return CMDU_TYPE_LINK_METRIC_RESPONSE;
		case CMDU_TYPE_AP_AUTOCONFIGURATION_SEARCH:
			return CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE;
		case CMDU_TYPE_AP_AUTOCONFIGURATION_WSC:
			return CMDU_TYPE_AP_AUTOCONFIGURATION_WSC;
		case CMDU_TYPE_AP_AUTOCONFIGURATION_RENEW:
			return CMDU_TYPE_AP_AUTOCONFIGURATION_RESPONSE;
		case CMDU_TYPE_HIGHER_LAYER_QUERY:
			return CMDU_TYPE_HIGHER_LAYER_RESPONSE;
		case CMDU_TYPE_INTERFACE_POWER_CHANGE_REQUEST:
			return CMDU_TYPE_INTERFACE_POWER_CHANGE_RESPONSE;
		case CMDU_TYPE_GENERIC_PHY_QUERY:
			return CMDU_TYPE_GENERIC_PHY_RESPONSE;
		default:
			break;
	}

	return CMDU_TYPE_NONE;
}

struct cmdu_buff *cmdu_alloc(int size)
{
#define CMDU_RESERVE_HEADSPACE	32

	struct cmdu_buff *n;
	uint8_t *p;


	p = calloc(1, sizeof(*n) + size + CMDU_RESERVE_HEADSPACE);
	if (!p)
		return NULL;

	fprintf(stderr, "%s: %d\n", __func__, __LINE__);
	n = (struct cmdu_buff *)p;
	n->head = (uint8_t *)(n + 1) + CMDU_RESERVE_HEADSPACE;
	n->end = n->head + size;
	n->data = n->head;
	n->cdata = NULL;
	//n->cdata = (struct cmdu_linear *)n->head;
	//n->cdata->hdr.version = 0;
	//n->data = (uint8_t *)(n->cdata + 1);
	n->tail = n->data;
	n->num_frags = 0;
	n->datalen = 0;
	n->len = 0;
	n->head -= 18;

	return n;
}

struct cmdu_buff *cmdu_alloc_default(void)
{
#define ETH_FRAME_SZ	1500

	return cmdu_alloc(ETH_FRAME_SZ);
}

void cmdu_free(struct cmdu_buff *c)
{
	if (c) {
		free(c);
		// TODO: fraglist
	}
}

int cmdu_size(struct cmdu_buff *c)
{
	return c ? c->datalen + sizeof(struct cmdu_header) : 0;
}

#if 0
int cmdu_reserve(struct cmdu_buff *c, size_t s)
{
	if (!c)
		return -1;

	if (c->head - (uint8_t *)(c + 1) < s)
		return -1;

	c->head -= s;

	return 0;
}
#endif


int cmdu_copy_tlvs_linear(struct cmdu_buff *c, uint8_t *tlvs, uint32_t tlvslen)
{
#if 0
	struct cmdu *n;


	if (!is_cmdu_type_valid(type))
		return NULL;

	//if (!is_tlv_stream_valid(type, tlvs, tlvslen))
	//	return NULL;


	n = calloc(1, sizeof(*n) + tlvslen * sizeof(uint8_t));
	if (!n)
		return NULL;

	n->hdr.version = 0;
	n->hdr.type = type;

	if (*mid == 0)
		*mid = cmdu_get_next_mid();

	n->hdr.mid = *mid;

	if (cmdu_should_relay(type))
		CMDU_SET_RELAY_MCAST(n);

#endif

	if (c->end - c->tail < tlvslen)
		return -1;

	memcpy(c->tail, tlvs, tlvslen);
	c->tail += tlvslen;
	c->datalen += tlvslen;

	return 0;
}

int cmdu_copy_tlvs(struct cmdu_buff *c, struct tlv *tv[], int tv_arrsize)
{
	uint16_t tlvslen = 0;
	int i;


	for (i = 0; i < tv_arrsize; i++)
		tlvslen += tv[i]->len;


	if (c->end - c->tail < tlvslen)
		return -1;


	for (i = 0; i < tv_arrsize; i++) {
		uint16_t tlen = tv[i]->len;

		*c->tail = tv[i]->type;
		buf_put_be16(c->tail + 1, tlen);
		memcpy(c->tail + 3, tv[i]->data, tlen);
		c->tail += tlen + sizeof(struct tlv);
		c->datalen += tlen + sizeof(struct tlv);
	}

	return 0;
}

int cmdu_put_tlv(struct cmdu_buff *c, struct tlv *t)
{
	uint16_t tlen;


	if (!c || !t)
		return -1;


	tlen = t->len;

	if (c->end - c->tail < tlen) {
		fprintf(stderr, "%s: %d: c->end = %p c->tail = %p\n",
			__func__, __LINE__, c->end, c->tail);

		return -1;
	}

	*c->tail = t->type;
	buf_put_be16(c->tail + 1, t->len);
	memcpy(c->tail + 3, t->data, tlen);
	c->tail += tlen + sizeof(*t);
	c->datalen += tlen + sizeof(*t);

	return 0;
}

int cmdu_put(struct cmdu_buff *c, uint8_t *bytes, int len)
{
	if (!c || !bytes)
		return -1;

	if (c->end - c->tail < len) {
		fprintf(stderr, "%s: %d: c->end = %p c->tail = %p\n",
			__func__, __LINE__, c->end, c->tail);

		return -1;
	}

	memcpy(c->tail, bytes, len);
	c->tail += len;
	c->datalen += len;

	return 0;
}

int cmdu_parse_tlvs(struct cmdu_buff *c, struct tlv *tv[][16],
		    struct tlv_policy *policy, int policy_len)
{
	int idx[policy_len];
	struct tlv *t;
	int len;
	int i;


	if (!c)
		return -1;

	for (i = 0; i < policy_len; i++) {
		memset(tv[i], 0, 16 * sizeof(struct tlv *));
		idx[i] = 0;
	}
	len = c->datalen;

	cmdu_for_each_tlv(t, c->data, len) {
		for (i = 0; i < policy_len; i++) {
			if (policy[i].type != t->type)
				continue;

			if (policy[i].minlen > 0 &&
			    tlv_length(t) < policy[i].minlen)
				continue;

			if (policy[i].maxlen > 0 &&
			    tlv_length(t) > policy[i].maxlen)
				continue;

			if (tv[i][0]) {
				if (policy[i].present == TLV_PRESENT_ONE)
					continue;
			}

			tv[i][idx[i]++] = t;
		}
	}

	return 0;
}

/* Find a tlv and pulls it from tlv stream.
 * This function is destructive.
 * Use cmdu_peek_tlv() for the non-destructive version.
 */
struct tlv *cmdu_get_tlv(struct cmdu_buff *c, uint8_t tlv_type)
{
	struct tlv *t, *tmp;
	int found = 0;
	int inlen;


	if (!c)
		return NULL;

	inlen = c->datalen;

	cmdu_for_each_tlv(t, c->data, inlen) {
		if (t->type == tlv_type) {
			found = 1;
			break;
		}
	}

	if (found) {
		uint16_t tlen = tlv_total_length(t);

		tmp = tlv_alloc(tlv_length(t));
		if (tmp)
			memcpy(tmp, t, tlen);

		inlen -= tlen;
		memmove(t, (uint8_t *)t + tlen, inlen);
		c->datalen -= tlen;
		return tmp;
	}

	return NULL;
}

struct tlv *cmdu_peek_tlv(struct cmdu_buff *c, uint8_t tlv_type)
{
	struct tlv *t;
	int len;

	if (!c)
		return NULL;

	len = c->datalen;

	cmdu_for_each_tlv(t, c->data, len) {
		if (t->type == tlv_type)
			return t;
	}

	return NULL;
}

struct cmdu_buff *cmdu_fragment(uint8_t *data, int datalen)
{
	struct cmdu_frag *frag_res = NULL;
	struct cmdu_frag *frag = NULL;
	struct cmdu_buff *cmdu = NULL;
	uint16_t tnextfraglen = 0;
	uint16_t tfraglen = 0;
	int frag_residue = 0;
	struct tlv *p = NULL;
	int remlen = datalen;
	uint8_t *ptr = data;
	uint16_t plen;
	int ppos = 0;
	int len = 0;
	int i;


	/* tlv_printf(data, datalen); */

	cmdu_for_each_tlv(p, data, remlen) {
		ptr = (uint8_t *)p;

		if (len + tlv_total_length(p) <= FRAG_DATA_SIZE_TLV) {
			len += tlv_total_length(p);
		} else {

			tfraglen = FRAG_DATA_SIZE_TLV - len;
			tnextfraglen = len + tlv_total_length(p) - FRAG_DATA_SIZE_TLV;
			if (tfraglen <= TLV_HLEN) {
				tfraglen = FRAG_DATA_SIZE_TLV;
				tnextfraglen = len + tlv_total_length(p) - tfraglen;
			}

			if (!cmdu) {
				cmdu = cmdu_alloc(FRAG_DATA_SIZE_TLV);
				if (!cmdu) {
					printf("-ENOMEM\n");
					return NULL;
				}

				memcpy(cmdu->data, ptr, FRAG_DATA_SIZE_TLV);
				cmdu->datalen += FRAG_DATA_SIZE;
				cmdu->num_frags = 0;
				buf_put_be16(&cmdu->data[FRAG_DATA_SIZE_TLV - tfraglen + 1],
					     tfraglen - TLV_HLEN);
			} else {
				if (frag_res) {
					frag->data[frag_res->len] = p->type;
					buf_put_be16(&frag_res->data[frag_res->len + 1],
						     frag_residue - TLV_HLEN);
					memcpy(&frag_res->data[frag_res->len + TLV_HLEN],
					       ptr + TLV_HLEN, frag_residue - TLV_HLEN);
					frag->len += frag_residue;
					frag_residue = 0;
					frag_res = NULL;
				} else {
					frag = calloc(1, FRAG_DATA_SIZE_TLV + sizeof(*frag));
					if (!frag)
						return NULL;

					frag->data = (uint8_t *)(frag + 1);
					frag->data[0] = p->type;
					buf_put_be16(&frag->data[1], tfraglen - TLV_HLEN);
					memcpy(&frag->data[TLV_HLEN], ptr + TLV_HLEN, tfraglen - TLV_HLEN);
					frag->len += tfraglen;
					list_add_tail(&frag->list, &cmdu->fraglist);
					cmdu->num_frags++;
				}
			}

			ppos = tfraglen;
			plen = tnextfraglen;

			while (plen + TLV_HLEN > FRAG_DATA_SIZE_TLV) {
				frag = calloc(1, FRAG_DATA_SIZE_TLV + sizeof(*frag));
				if (!frag)
					return NULL;

				frag->data = (uint8_t *)(frag + 1);
				frag->data[0] = p->type;
				buf_put_be16(&frag->data[1], FRAG_DATA_SIZE);
				memcpy(&frag->data[TLV_HLEN], &ptr[ppos], FRAG_DATA_SIZE);
				frag->len += FRAG_DATA_SIZE_TLV;
				list_add_tail(&frag->list, &cmdu->fraglist);
				cmdu->num_frags++;

				plen -= FRAG_DATA_SIZE;
				ppos += FRAG_DATA_SIZE;
			}

			len = 0;

			/* residue */
			if (plen) {
				frag = calloc(1, FRAG_DATA_SIZE_TLV + sizeof(*frag));
				if (!frag)
					return NULL;

				frag->data = (uint8_t *)(frag + 1);
				frag->data[0] = p->type;
				buf_put_be16(&frag->data[1], plen);
				memcpy(&frag->data[TLV_HLEN], &ptr[ppos], plen);
				frag->len += plen + TLV_HLEN;
				list_add_tail(&frag->list, &cmdu->fraglist);
				cmdu->num_frags++;
				if (frag->len + TLV_HLEN < FRAG_DATA_SIZE_TLV) {
					frag_res = frag;
					frag_residue = FRAG_DATA_SIZE_TLV - frag->len;
				} else {
					frag_res = NULL;
					frag_residue = 0;
				}

				if (FRAG_DATA_SIZE_TLV - frag->len > TLV_HLEN)
					len = frag->len;
			}
		}
	}


#ifdef I1905_DEBUG
	printf("\ncmdu fragments\n");
	printf("CMDU: len = %d\n", cmdu->datalen + TLV_HLEN);
	for (i = 0; i < cmdu->datalen + TLV_HLEN; i++)
		printf("%02x ", cmdu->data[i] & 0xff);

	printf("\n\n");

	list_for_each_entry(frag, &cmdu->fraglist, list) {
		printf("FRAGMENT: fraglen = %d\n", frag->len);
		for (i = 0; i < frag->len; i++) {
			printf("%02x ", frag->data[i] & 0xff);
		}
		printf("\n\n");
	}
#endif

	return cmdu;
}
