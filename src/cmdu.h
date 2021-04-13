/*
 * cmdu.h
 * implments structs and functions for CMDU manipulation.
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */



#ifndef CMDU_H
#define CMDU_H

#include <stdint.h>
#include <pthread.h>
#include <sys/time.h>
#include <libubox/list.h>

#include "bufutil.h"
#include "hlist.h"

/** struct cmdu_header - IEEE1905 CMDU header */
struct cmdu_header {
	uint8_t version;
	uint8_t rsvd;		/**< reserved */
	uint16_t type;
	uint16_t mid;		/**< message id */
	uint8_t fid;		/**< fragment id */
	uint8_t flag;
} __attribute__ ((packed));

#define IS_CMDU_LAST_FRAGMENT(c)	!!((c)->hdr.flag & 0x80)
#define IS_CMDU_RELAY_MCAST(c)		!!((c)->hdr.flag & 0x40)

#define CMDU_SET_LAST_FRAGMENT(c)	(c)->hdr.flag |= 0x80
#define CMDU_SET_RELAY_MCAST(c)		(c)->hdr.flag |= 0x40

#define CMDU_DEFAULT_TIMEOUT		1000


struct cmdu_linear {
	struct cmdu_header hdr;
	uint8_t data[];
} __attribute__ ((packed));


#define TLV_HLEN		3
#define FRAG_DATA_SIZE_TLV	1492
#define FRAG_DATA_SIZE		(FRAG_DATA_SIZE_TLV - TLV_HLEN)

struct cmdu_frag {
	uint8_t *data;
	uint16_t len;
	struct list_head list;
};
/**
 * @struct cmdu_buff
 * @brief control structure for a CMDU buffer
 *
 * This control structure abstracts out a CMDU frame. In addition to holding
 * pointer to the actual CMDU frame, it holds meta information about the CMDU,
 * viz. for a receive CMDU which interface it arrived on, sender's macaddress
 * etc.
 *
 * APIs are provided for working with cmdu_buff. Function for iterating through
 * TLVs in a CMDU, adding TLV, getting size of CMDU frame etc.
 *
 * On the transmit and receive path, it is possible to achieve zero-memcpy for
 * CMDU manipulation including inserting/extracting the ethernet frame header.
 */
struct cmdu_buff {
	uint8_t *head;
	uint8_t *data;
	uint8_t *tail;
	uint8_t *end;
	uint8_t dev_macaddr[6];
	char dev_ifname[16];
	uint8_t origin[6];
	uint16_t datalen;
	uint16_t len;
	struct cmdu_linear *cdata;
	uint32_t num_frags;
	struct list_head fraglist;
	struct list_head list;
};

/**
 * @enum tlv_presence
 * @brief defines the policy for occurrences of a TLV in a CMDU frame.
 */
enum tlv_presence {
	TLV_PRESENT_UNDEFINED,
	TLV_PRESENT_ONE,	/**< only one tlv of this type present */
	TLV_PRESENT_MORE,	/**< one or more tlv of the same type present */
	TLV_PRESENT_NUM,
};

struct tlv_policy {
	uint8_t type;
	uint16_t minlen;
	uint16_t maxlen;
	enum tlv_presence present;
};

/**
 * @struct tlv
 * @brief defines a IEEE1905 TLV
 */
struct tlv {
	uint8_t type;
	uint16_t len;
	uint8_t data[];
} __attribute__ ((packed));

/**
 * Allocates a TLV
 * @param[in] datalen length of tlv data in bytes
 * @param[out] band  band struct wifi_band type
 *
 * @return newly allocated tlv on success, or NULL if failed.
 */
struct tlv *tlv_alloc(uint16_t datalen);
void tlv_zero(struct tlv *t);
int tlv_ok(struct tlv *t, int rem);
struct tlv *tlv_next(struct tlv *t, int *rem);
uint16_t tlv_length(struct tlv *t);
uint16_t tlv_total_length(struct tlv *t);
void tlv_free_linear(struct tlv *t);



struct cmdu_buff *cmdu_alloc(int size);
struct cmdu_buff *cmdu_alloc_default(void);
struct cmdu_buff *cmdu_alloc_simple(uint16_t type, uint16_t *mid);

struct cmdu_buff *cmdu_alloc_custom(uint16_t type, uint16_t *mid,
				    char *ifname, uint8_t *origin,
				    uint8_t *tlvs, uint32_t tlvslen);

void cmdu_free(struct cmdu_buff *c);

static inline void cmdu_set_type(struct cmdu_buff *c, uint16_t type)
{
	if (c && c->cdata)
		buf_put_be16((uint8_t *)&c->cdata->hdr.type, type);
}

static inline uint16_t cmdu_get_type(struct cmdu_buff *c)
{
	return (c && c->cdata) ?
		buf_get_be16((uint8_t *)&c->cdata->hdr.type) : 0xffff;
}

static inline void cmdu_set_mid(struct cmdu_buff *c, uint16_t mid)
{
	if (c && c->cdata)
		buf_put_be16((uint8_t *)&c->cdata->hdr.mid, mid);
}

static inline uint16_t cmdu_get_mid(struct cmdu_buff *c)
{
	return (c && c->cdata) ?
		buf_get_be16((uint8_t *)&c->cdata->hdr.mid) : 0xffff;
}

static inline void cmdu_set_fid(struct cmdu_buff *c, uint8_t fid)
{
	if (c && c->cdata)
		c->cdata->hdr.fid = fid;
}

static inline uint8_t cmdu_get_fid(struct cmdu_buff *c)
{
	return (c && c->cdata) ? c->cdata->hdr.fid : 0xff;
}

static inline uint8_t *cmdu_get_origin(struct cmdu_buff *c)
{
	return c ? c->origin : NULL;
}

int cmdu_size(struct cmdu_buff *c);
uint16_t cmdu_get_next_mid(void);
uint16_t cmdu_init_mid(void);
uint16_t cmdu_expect_response(uint16_t req_type);
int cmdu_should_relay(uint16_t type);
int is_cmdu_type_valid(uint16_t type);
int is_cmdu_type_response(uint16_t type);
int is_cmdu_tlv_required(uint16_t type);

int cmdu_validate(struct cmdu_buff *c, int max_tlvtype,
		       struct tlv_policy *policy);

int cmdu_parse_tlvs(struct cmdu_buff *c, struct tlv *tv[][16],
		    struct tlv_policy *policy, int policy_len);


int cmdu_copy_tlvs_linear(struct cmdu_buff *c, uint8_t *tlvs, uint32_t tlvslen);
int cmdu_copy_tlvs(struct cmdu_buff *c, struct tlv *tv[], int tv_arrsize);
struct cmdu_buff *cmdu_clone(struct cmdu_buff *frm);

struct tlv *cmdu_reserve_tlv(struct cmdu_buff *c, uint16_t tlv_datalen);
int cmdu_put_tlv(struct cmdu_buff *c, struct tlv *t);
int cmdu_put(struct cmdu_buff *c, uint8_t *bytes, int len);
int cmdu_put_eom(struct cmdu_buff *c);

struct tlv *cmdu_extract_tlv(struct cmdu_buff *c, uint8_t tlv_type);
struct tlv *cmdu_peek_tlv(struct cmdu_buff *c, uint8_t tlv_type);
int cmdu_reserve(struct cmdu_buff *c, size_t s);
int cmdu_expand(struct cmdu_buff *c, size_t newsize);
int cmdu_send(struct cmdu_buff *c);

struct cmdu_buff *cmdu_fragment(uint8_t *data, int datalen);

const char *cmdu_type2str(uint16_t type);


#define cmdu_for_each_tlv(pos, tlvs, rem)	\
	for (pos = (struct tlv *) tlvs;		\
	     tlv_ok(pos, rem);			\
	     pos = tlv_next(pos, &rem))




struct cmdu_queue {
	struct list_head q;
	pthread_mutex_t lock;
	pthread_cond_t empty;
};

extern int cmdu_queue_init(struct cmdu_queue *q);
extern int cmdu_queue_destroy(struct cmdu_queue *q);
extern void cmdu_queue_flush(struct cmdu_queue *q);
extern void cmdu_queue_wait(struct cmdu_queue *q);
extern void cmdu_queue_signal(struct cmdu_queue *q);
extern void cmdu_enqueue(struct cmdu_queue *q, struct cmdu_buff *c);
extern struct cmdu_buff *cmdu_dequeue(struct cmdu_queue *q);


struct cmdu_frag_rx {
	struct cmdu_buff *cmdu;
	uint16_t type;
	uint16_t mid;
	uint8_t fid;
	bool last_frag;
	uint8_t origin[6];
	struct cmdu_frag_rx *next, *last;
	uint32_t tlen;
	uint16_t numfrags;
	struct hlist_node hlist;
	uint32_t ageing_time;    /* in msecs */
	struct timeval ageing_tmo;
};

#ifndef MAC_ADDR_HASH
#define MAC_ADDR_HASH(_a)	(_a[0] ^ _a[1] ^ _a[2] ^ _a[3] ^ _a[4] ^ _a[5])
#endif

#define NUM_FRAGMENTS	128

// TODO: improve func
#define cmdu_frag_hash(t, m, o)		\
		((MAC_ADDR_HASH(o) ^ (t) ^ (m)) & (NUM_FRAGMENTS - 1))

struct cmdufrag_queue {
	pthread_mutex_t qlock;
	struct hlist_head table[NUM_FRAGMENTS];
	int pending_cnt;
	atimer_t ageing_timer;
	struct timeval next_tmo;
};

int cmdufrag_queue_init(void *rxfq);
int cmdufrag_queue_destroy(void *rxfq);
int cmdufrag_queue_enqueue(void *rxfq, struct cmdu_buff *frag, uint32_t timeout);
struct cmdu_buff *cmdu_defrag(void *rxfq, struct cmdu_buff *lastfrag);

#endif /* CMDU_H */
