/*
 * 1905_dm.h
 * IEEE-1905 data model definitions as per TR-181.
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */

#ifndef I1905_DM_H
#define I1905_DM_H


#include <stdint.h>
#include <stdbool.h>
#include <time.h>

#include <netinet/in.h>
#include <arpa/inet.h>


enum i1905_version {
	I1905_VERSION_DOT_1,
	I1905_VERSION_DOT_1A,
	I1905_VERSION_INVALID,
};

enum i1905_registrar_type {
	I1905_REGISTRAR_NONE,
	I1905_REGISTRAR_2G    = 1 << 0,
	I1905_REGISTRAR_5G    = 1 << 1,
	I1905_REGISTRAR_60G   = 1 << 2,

	//_I1905_REGISTRAR_MAX,
	//I1905_NUM_REGISTRAR = _I1905_REGISTRAR_MAX,
};

enum i1905_security_method {
	I1905_SECURITY_UNKNOWN,
	I1905_SECURITY_UCPK,
	I1905_SECURITY_PBC,
	I1905_SECURITY_NFC,
	I1905_SECURITY_INVALID,
};

enum i1905_ifpowerstate {
	I1905_IFPOWER_ON,
	I1905_IFPOWER_PS,
	I1905_IFPOWER_OFF,
	I1905_IFPOWER_NOTSUPP,
	I1905_IFPOWER_INVALID,
};


struct i1905_registrar {
	uint8_t type;
	uint8_t macaddr[6];
	struct list_head list;
};

struct i1905_metric {
	bool br_present;
	uint32_t tx_errors;
	uint32_t rx_errors;
	uint32_t tx_packets;
	uint32_t rx_packets;
	uint32_t available;		/* in percentage */
	uint32_t max_rate;		/* max throughput at MAC layer */
	uint32_t max_phyrate;
	uint8_t rssi;			/* FIXME: average rssi */
};

/* remote interface */
struct i1905_rinterface {
	uint8_t macaddr[6];
	uint32_t tsp_topology;
	uint32_t tsp_bpdu;
	struct list_head list;
};

struct i1905_net_neighbor_metric {
	uint8_t peer_macaddr[6];
	struct i1905_metric m;
	struct list_head list;
};

/* 1905 neighbors reported by a neighbor in Topology Response */
struct i1905_net_neighbor {
	uint8_t local_macaddr[6];
	uint8_t aladdr[6];
	bool br_present;
	//uint8_t num_ifaces;
	//struct list_head riflist;	/* list of struct i1905_rinterface */
	uint8_t num_metrics;
	struct list_head metriclist;	/* list of i1905_net_neighbor_metric*/
	struct list_head list;
};

/* non-1905 neighbors reported by a neighbor in Topology Response */
struct i1905_net_non1905_neighbor {
	//uint8_t local_macaddr[6];
	uint8_t macaddr[6];
	struct list_head list;
};

struct i1905_genphy {
	uint8_t oui[3];
	uint8_t variant;
	char *url;
};

struct i1905_vendor_info {
	uint8_t oui[3];
	uint8_t *data;
	struct list_head list;
};


enum i1905_fwdrule_mask {
	I1905_FWDRULE_SRC     = 1 << 0,
	I1905_FWDRULE_DST     = 1 << 1,
	I1905_FWDRULE_TYPE    = 1 << 2,
	I1905_FWDRULE_VID     = 1 << 3,
	I1905_FWDRULE_PCP     = 1 << 4,
	I1905_FWDRULE_UNVALID = 1 << 5,
};

enum i1905_mediatype {
	I1905_802_3U_FAST_ETHERNET       = (0x0000),
	I1905_802_3AB_GIGABIT_ETHERNET   = (0x0001),
	I1905_802_11B_2_4_GHZ            = (0x0100),
	I1905_802_11G_2_4_GHZ            = (0x0101),
	I1905_802_11A_5_GHZ              = (0x0102),
	I1905_802_11N_2_4_GHZ            = (0x0103),
	I1905_802_11N_5_GHZ              = (0x0104),
	I1905_802_11AC_5_GHZ             = (0x0105),
	I1905_802_11AD_60_GHZ            = (0x0106),
	I1905_802_11AF_GHZ               = (0x0107),
	I1905_802_11AX_2_4_GHZ           = (0x0108),  /* 11ax */
	I1905_802_11AX_5_GHZ             = (0x0109),  /* 11ax */
	I1905_1901_WAVELET               = (0x0200),
	I1905_1901_FFT                   = (0x0201),
	I1905_MOCA_V1_1                  = (0x0300),
	I1905_MEDIA_UNKNOWN              = (0xFFFF),
};


#define IS_MEDIA_1901(m)	\
	((m) == I1905_1901_WAVELET || (m) == I1905_1901_FFT)


#define IS_MEDIA_WIFI(m)	\
	((m) >= I1905_802_11B_2_4_GHZ && (m) <= I1905_802_11AX_5_GHZ)


#define IS_MEDIA_WIFI_5GHZ(m)			\
	((m) == I1905_802_11A_5_GHZ ||		\
	 (m) == I1905_802_11N_5_GHZ ||		\
	 (m) == I1905_802_11AC_5_GHZ ||		\
	 (m) == I1905_802_11AX_5_GHZ)

#define IS_MEDIA_WIFI_2GHZ(m)			\
	((m) == I1905_802_11B_2_4_GHZ ||	\
	 (m) == I1905_802_11G_2_4_GHZ ||	\
	 (m) == I1905_802_11N_2_4_GHZ ||	\
	 (m) == I1905_802_11AX_2_4_GHZ)


struct i1905_fwdrule {
	struct list_head iflist;	/* list of ifnames/macaddres FIXME */
	uint32_t mask;			/* bitmap of I1905_FWDRULE_* */
	uint8_t dst[6];
	uint8_t src[6];
	uint16_t ethtype;
	uint16_t vid;
	uint8_t pcp;
	struct list_head list;
};


struct i1905_fwdtable {
	bool allow;
	struct list_head rulelist;
};


//struct i1905_iflink {
struct i1905_neighbor_interface {
	uint8_t macaddr[6];		/* InterfaceId of nbr */
	uint8_t aladdr[6];
	bool has_bridge;
	enum i1905_mediatype media;	/* from nbr's Topology response */
	struct i1905_genphy genphy;
	struct i1905_metric metric;
	struct list_head list;
	time_t tsp;
	atimer_t staletimer;
	struct i1905_interface *iface;
};

struct i1905_non1905_neighbor {
	uint8_t macaddr[6];
	struct list_head list;
};

struct i1905_interface {
	char ifname[16];
	uint32_t ifindex;
	uint8_t macaddr[6];
	uint8_t aladdr[6];		/* FIXME: or have i1905_device ptr? */
	uint32_t ifstatus;
	bool authenticated;
	bool pbc_supported;
	bool pbc_ongoing;
	bool is_registrar;

	bool invalid;
	bool is_brif;			/* whether a bridged interface */
	uint32_t brport;
	uint32_t br_ifindex;		/* when is_brif = true */

	void *device;			/* points to device it belongs */

	enum i1905_mediatype media;	/* media type */
	uint8_t *mediainfo;		/* ieee80211_info, ieee1901_info etc. */

	struct i1905_genphy genphy;

	bool allow_ifpower;		/* allow set power state ? */
	enum i1905_ifpowerstate power;

	uint32_t num_vendor;
	struct list_head vendorlist;	/* list of vendor properties */

	uint32_t num_ipaddrs;
	struct ip_address *ipaddrs;

	uint32_t num_links;		/* number of i1905_neighbor_interface */
	//struct list_head iflinklist;	/* i1905_iflink (or i1905_neighbor_interface) */

	uint32_t num_neighbor_non1905;
	struct list_head non1905_nbrlist; // XXX: moved from device due to TLV
	struct list_head nbriflist;       /* list of i1905_neighbor_interface */

	struct list_head list;
	void *priv;			/* interface private data */
};

struct i1905_security {
	enum i1905_security_method method;
	uint8_t password[64];
};


enum ip4addr_type {
	IP4_TYPE_UNKNOWN,
	IP4_TYPE_DHCP,
	IP4_TYPE_STATIC,
	IP4_TYPE_AUTOIP,
};

struct i1905_ipv4 {
	uint8_t macaddr[6];
	struct in_addr addr;
	enum ip4addr_type type;
	struct in_addr dhcpserver;
	struct list_head list;
};

enum ip6addr_type {
	IP6_TYPE_UNKNOWN,
	IP6_TYPE_LINKLOCAL,
	IP6_TYPE_DHCP,
	IP6_TYPE_STATIC,
	IP6_TYPE_SLAAC,
};

struct i1905_ipv6 {
	uint8_t macaddr[6];
	struct in6_addr addr;
	enum ip6addr_type type;
	struct in6_addr origin;
	struct list_head list;
};

struct i1905_bridge_tuple {
	uint8_t num_macs;
	uint8_t *macaddrs;	/* array of interface macaddress */
	struct list_head list;
};

struct i1905_selfdevice;

/* represents another 1905 device in the network */
struct i1905_device {
	time_t tsp;
	atimer_t agetimer;
	//bool changed;			/* flag topo change notification */
	bool enabled;
	uint8_t aladdr[6];		/* AL macaddress */
	enum i1905_version version;
	uint8_t regband;		/* bitmap of i1905_registrar_type */

	char name[64];
	char manufacturer[64];
	char model[64];
	char *url;

	uint32_t num_vendor;
	uint32_t num_ipv4;
	uint32_t num_ipv6;
	uint32_t num_interface;
	uint32_t num_neighbor_non1905;
	uint32_t num_neighbor_1905;
	uint32_t num_neighbor_l2;
	uint32_t num_brtuple;

	struct list_head ipv4list;	/* list of i1905_ipv4 */
	struct list_head ipv6list;	/* list of i1905_ipv6 */
	struct list_head vendorlist;	/* list of i1905_vendor_info */
	struct list_head iflist;	/* list of i1905_interface */
	struct list_head non1905_nbrlist;
	struct list_head nbrlist;       /* list of struct i1905_net_neighbor */
	struct list_head l2_nbrlist;
	struct list_head brlist;	/* list of i1905_bridge_tuple */

	struct i1905_security security;
	//struct list_head reglist;	/* list of i1905_registrar in network */

	struct i1905_selfdevice *dev;
	struct list_head list;
};


struct i1905_topology {
	bool enable;
	uint8_t status;
	//TODO: changelog table
	uint32_t num_devices;
	struct list_head devlist;	/* list of i1905_device */
};


struct i1905_master_interface {
	char ifname[16];
	uint32_t ifindex;
	uint8_t macaddr[6];
	uint32_t ifstatus;
	uint32_t num_ipaddrs;
	struct ip_address *ipaddrs;
	struct list_head list;
};

/* represents own 1905 device */
struct i1905_selfdevice {
	uint32_t tsp;
	bool enabled;
	uint8_t aladdr[6];		/* AL macaddress */
	enum i1905_version version;
	uint8_t regband;		/* bitmap of i1905_registrar_type */

	uint8_t name[64];
	uint8_t manufacturer[64];
	uint8_t model[64];
	char *url;

	uint32_t num_interface;
	struct list_head iflist;	/* list of i1905_interface */

	uint32_t num_master_interface;
	struct list_head miflist;

	struct i1905_fwdtable fwd;
	struct i1905_topology topology;

	struct i1905_security security;
	uint8_t netregistrar[3][6];	/* macaddress of network registrars */
};


/* 1905 data model */
struct i1905_dm {
	struct i1905_selfdevice self;
};


#endif /* I1905_DM_H */
