/*
 * 1905_tlvs.h: IEEE-1905 TLV related functions
 */

#ifndef _1905_TLVS_H_
#define _1905_TLVS_H_

#include <stdint.h>
#include <stdbool.h>
#include <linux/types.h>




#define TLV_TYPE_END_OF_MESSAGE                      (0)
#define TLV_TYPE_AL_MAC_ADDRESS_TYPE                 (1)
#define TLV_TYPE_MAC_ADDRESS_TYPE                    (2)
#define TLV_TYPE_DEVICE_INFORMATION_TYPE             (3)
#define TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES        (4)
#define TLV_TYPE_NON_1905_NEIGHBOR_DEVICE_LIST       (6)
#define TLV_TYPE_NEIGHBOR_DEVICE_LIST                (7)
#define TLV_TYPE_LINK_METRIC_QUERY                   (8)
#define TLV_TYPE_TRANSMITTER_LINK_METRIC             (9)
#define TLV_TYPE_RECEIVER_LINK_METRIC                (10)
#define TLV_TYPE_VENDOR_SPECIFIC                     (11)
#define TLV_TYPE_LINK_METRIC_RESULT_CODE             (12)
#define TLV_TYPE_SEARCHED_ROLE                       (13)
#define TLV_TYPE_AUTOCONFIG_FREQ_BAND                (14)
#define TLV_TYPE_SUPPORTED_ROLE                      (15)
#define TLV_TYPE_SUPPORTED_FREQ_BAND                 (16)
#define TLV_TYPE_WSC                                 (17)
#define TLV_TYPE_PUSH_BUTTON_EVENT_NOTIFICATION      (18)
#define TLV_TYPE_PUSH_BUTTON_JOIN_NOTIFICATION       (19)
#define TLV_TYPE_GENERIC_PHY_DEVICE_INFORMATION      (20)
#define TLV_TYPE_DEVICE_IDENTIFICATION               (21)
#define TLV_TYPE_CONTROL_URL                         (22)
#define TLV_TYPE_IPV4                                (23)
#define TLV_TYPE_IPV6                                (24)
#define TLV_TYPE_GENERIC_PHY_EVENT_NOTIFICATION      (25)
#define TLV_TYPE_1905_PROFILE_VERSION                (26)
#define TLV_TYPE_POWER_OFF_INTERFACE                 (27)
#define TLV_TYPE_INTERFACE_POWER_CHANGE_INFORMATION  (28)
#define TLV_TYPE_INTERFACE_POWER_CHANGE_STATUS       (29)
#define TLV_TYPE_L2_NEIGHBOR_DEVICE                  (30)

#define TLV_TYPE_LAST                                (30)


/* Media types */
#define MEDIA_TYPE_IEEE_802_3U_FAST_ETHERNET       (0x0000)
#define MEDIA_TYPE_IEEE_802_3AB_GIGABIT_ETHERNET   (0x0001)
#define MEDIA_TYPE_IEEE_802_11B_2_4_GHZ            (0x0100)
#define MEDIA_TYPE_IEEE_802_11G_2_4_GHZ            (0x0101)
#define MEDIA_TYPE_IEEE_802_11A_5_GHZ              (0x0102)
#define MEDIA_TYPE_IEEE_802_11N_2_4_GHZ            (0x0103)
#define MEDIA_TYPE_IEEE_802_11N_5_GHZ              (0x0104)
#define MEDIA_TYPE_IEEE_802_11AC_5_GHZ             (0x0105)
#define MEDIA_TYPE_IEEE_802_11AD_60_GHZ            (0x0106)
#define MEDIA_TYPE_IEEE_802_11AF_GHZ               (0x0107)
#define MEDIA_TYPE_IEEE_1901_WAVELET               (0x0200)
#define MEDIA_TYPE_IEEE_1901_FFT                   (0x0201)
#define MEDIA_TYPE_MOCA_V1_1                       (0x0300)
#define MEDIA_TYPE_UNKNOWN                         (0xFFFF)



/* IEEE802.11 frequency bands */
#define IEEE80211_FREQUENCY_BAND_2_4_GHZ           (0x00)
#define IEEE80211_FREQUENCY_BAND_5_GHZ             (0x01)
#define IEEE80211_FREQUENCY_BAND_60_GHZ            (0x02)


/* IEEE80211 roles */
#define IEEE80211_ROLE_REGISTRAR                   (0x00)

#define IEEE80211_ROLE_AP                          (0x0)
#define IEEE80211_ROLE_STA                         (0x4)
#define IEEE80211_ROLE_P2P_CLIENT                  (0x8)
#define IEEE80211_ROLE_P2P_GO                      (0x9)
#define IEEE80211_ROLE_AD_PCP                      (0xa)


typedef uint8_t macaddr_t[6];



/* TLV: End of message */
struct tlv_eom {
};

/* TLV: Vendor specific info */
struct tlv_vendor_specific {
	uint8_t oui[3];
	uint16_t num_bytes;
	uint8_t bytes[];
} __attribute__((packed));


/* TLV: AL mac-address */
struct tlv_aladdr {
	uint8_t macaddr[6];
} __attribute__ ((packed));


/* TLV: mac-address */
struct tlv_macaddr {
	uint8_t macaddr[6];
} __attribute__((packed));


/* IEEE 802.11 media specific info */
struct ieee80211_info {
	uint8_t bssid[6];
	uint8_t role;
	uint8_t ap_bandwidth;
	uint8_t ap_channel_seg0_idx;
	uint8_t ap_channel_seg1_idx;
} __attribute__ ((packed));

/* IEEE 1901 media specific info */
struct ieee1901_info {
	uint8_t netid[7];
} __attribute__((packed));

struct local_interface {
	uint8_t macaddr[6];
	uint16_t mediatype;	/* One of the MEDIA_TYPE_* values */
	uint8_t sizeof_mediainfo;
	uint8_t mediainfo[];	/* ieee80211_info, ieee1901_info etc. */
}__attribute__((packed));

/* TLV: device information */
struct tlv_device_info {
	uint8_t aladdr[6];
	uint8_t num_interface;
	struct local_interface interface[];
} __attribute__((packed));


struct device_bridge_tuple_macaddr {
	uint8_t macaddr[6];
} __attribute__ ((packed));

struct device_bridge_tuple {
	uint8_t num_macaddrs;
	struct device_bridge_tuple_macaddr addr[];
} __attribute__ ((packed));

/* TLV: Device bridging capability */
struct tlv_device_bridge_caps {
	uint8_t num_tuples;
	struct device_bridge_tuple tuple[];
} __attribute__((packed));



struct non1905_neighbor {
	uint8_t macaddr[6];
};

/* TLV: non-1905 neighbor devices */
struct tlv_non1905_neighbor {
	uint8_t local_macaddr[6];
	uint8_t num_non1905_nbrs;
	struct non1905_neighbor non1905_nbr[];
} __attribute__((packed));


struct i1905_neighbor {
	uint8_t aladdr[6];
	uint8_t has_bridge;
} __attribute__((packed));

/* TLV: 1905 neighbor devices */
struct tlv_1905neighbor {
	uint8_t local_macaddr[6];
	uint8_t num_1905nbrs;
	struct i1905_neighbor nbr[];
} __attribute__((packed));



#define LINKMETRIC_QUERY_NEIGHBOR_ALL		(0x00)
#define LINKMETRIC_QUERY_NEIGHBOR_SPECIFIC	(0x01)

#define LINKMETRIC_QUERY_TYPE_TX		(0x00)
#define LINKMETRIC_QUERY_TYPE_RX		(0x01)
#define LINKMETRIC_QUERY_TYPE_BOTH		(0x02)

/* TLV: link metric query */
struct tlv_linkmetric_query {
	uint8_t nbr_type;
	uint8_t nbr_macaddr[6];
	uint8_t query_type;
};

struct tx_link_info {
	uint8_t local_macaddr[6];
	uint8_t neighbor_macaddr[6];
	uint16_t mediatype;		/* one of MEDIA_TYPE_* */
	uint8_t has_bridge;
	uint32_t errors;
	uint32_t packets;
	uint16_t max_throughput;	/* estimated mac thput in Mbps */
	uint16_t availability;		/* in %age */
	uint16_t phyrate;		/* estimated phy rate in Mbps */
} __attribute__((packed));

/* TLV: transmitter link metric */
struct tlv_tx_linkmetric {
	uint8_t aladdr[6];
	uint8_t neighbor_aladdr[6];

	uint8_t num_tx_links;
	struct tx_link_info link[];
} __attribute__((packed));



struct rx_link_info {
	uint8_t local_macaddr[6];
	uint8_t neighbor_macaddr[6];
	uint16_t mediatype;
	uint32_t errors;
	uint32_t packets;
	int8_t rssi;			/* in dBm */
} __attribute__((packed));

/* TLV: receiver link metric */
struct receiverLinkMetricTLV {
	uint8_t aladdr[6];
	uint8_t neighbor_aladdr[6];
	uint8_t num_rx_links;
	struct rx_link_info link[];
} __attribute__((packed));


#define LINKMETRIC_RESULT_INVALID_NEIGHBOR  (0x00)

/* TLV: link metric result code */
struct tlv_linkmetric_result {
	uint8_t code;
} __attribute__((packed));

/* TLV: searched role */
struct tlv_searched_role {
	uint8_t role;		/* one of IEEE80211_ROLE_* */
} __attribute__((packed));

/* TLV: autoconfig frequency band */
struct tlv_autoconfig_band {
	uint8_t band;		/* one of IEEE80211_FREQUENCY_BAND_* */
} __attribute__((packed));

/* TLV: supported role */
struct tlv_supported_role {
	uint8_t role;		/* one of IEEE80211_ROLE_* */
} __attribute__((packed));

/* TLV: supported frequency band */
struct tlv_supported_band {
	uint8_t band;		/* one of IEEE80211_FREQUENCY_BAND_* */
} __attribute__((packed));


/* TLV: wsc */
struct tlv_wsc {
	uint16_t framelen;
	uint8_t frame[];
} __attribute__((packed));


struct media_info {
	uint16_t type;
	uint8_t sizeof_info;
	uint8_t info[];		/* ieee80211_info, ieee1901_info etc. */
} __attribute__((packed));

/* TLV: push button event notification */
struct tlv_pbc_notification {
	uint8_t num_media;
	struct media_info media[];
} __attribute__((packed));


/* TLV: push button join notification */
struct tlv_pbc_join_notification {
	uint8_t aladdr[6];
	uint16_t mid;
	uint8_t macaddr[6];
	uint8_t new_macaddr[6];
} __attribute__((packed));




////////////////////////////////////////////////////////////////////////////////
// Generic PHY device information TLV associated structures ("Section 6.4.21")
////////////////////////////////////////////////////////////////////////////////
//
/* Generic phy common structure used in "Tables 6.29, 6.36 and 6.38" */
struct _genericPhyCommonData {
	uint8_t oui[3];
	uint8_t variant_index;
	uint8_t media_specific_bytes_nr;
	uint8_t *media_specific_bytes;
};

struct _genericPhyDeviceEntries {
	uint8_t local_interface_address[6];
	// MAC address of the local interface

	struct _genericPhyCommonData generic_phy_common_data;
	// This structure contains the OUI,
	// variant index and media specific
	// information of the local interface

	uint8_t variant_name[32];	// Variant name UTF-8 string (NULL
	// terminated)

	uint8_t generic_phy_description_xml_url_len;
	char *generic_phy_description_xml_url;
	// URL to the "Generic Phy XML Description
	// Document" of the variant.
	// The string is
	// 'generic_phy_description_xml_url_len'
	// bytes long including the final NULL
	// character.

};
struct genericPhyDeviceInformationTypeTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_GENERIC_PHY_DEVICE_INFORMATION

	uint8_t al_mac_address[6];	// 1905 AL MAC address of the device

	uint8_t local_interfaces_nr;
	struct _genericPhyDeviceEntries *local_interfaces;
	// List of local interfaces that are
	// going to be reported as
	// MEDIA_TYPE_UNKNOWN
};

////////////////////////////////////////////////////////////////////////////////
// Device identification type TLV associated structures ("Section 6.4.22")
////////////////////////////////////////////////////////////////////////////////
struct deviceIdentificationTypeTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_DEVICE_IDENTIFICATION

	char friendly_name[64];	// Friendly name UTF-8 string (NULL
	// terminated)

	char manufacturer_name[64];	// Manufacturer name UTF-8 string (NULL
	// terminated)

	char manufacturer_model[64];	// Manufacturer modem UTF-8 string (NULL
	// terminated)

};

////////////////////////////////////////////////////////////////////////////////
// Control URL type TLV associated structures ("Section 6.4.23")
////////////////////////////////////////////////////////////////////////////////
struct controlUrlTypeTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_CONTROL_URL

	char *url;		// Pointer to a NULL terminated string
	// containing the URL to a control or
	// WebUI of the device
};

////////////////////////////////////////////////////////////////////////////////
// IPv4 type TLV associated structures ("Section 6.4.24")
////////////////////////////////////////////////////////////////////////////////
struct _ipv4Entries {
#define IPV4_TYPE_UNKNOWN (0)
#define IPV4_TYPE_DHCP    (1)
#define IPV4_TYPE_STATIC  (2)
#define IPV4_TYPE_AUTOIP  (3)
	uint8_t type;		// One of the values from above

	uint8_t ipv4_address[4];	// IPv4 address associated to the interface

	uint8_t ipv4_dhcp_server[4];	// IPv4 address of the DHCP server (if
	// known, otherwise set to all zeros)
};
struct _ipv4InterfaceEntries {
	uint8_t mac_address[6];	// MAC address of the interface whose IPv4s
	// are going to be reported.
	//
	//   NOTE: The standard says it can also
	//   be an AL MAC address instead of an
	//   interface MAC address.
	//   In that case I guess *all* IPv4s of
	//   the device (no matter the interface
	//   they are "binded" to) are reported.

	uint8_t ipv4_nr;
	struct _ipv4Entries *ipv4;	// List of IPv4s associated to this
	// interface
};
struct ipv4TypeTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_IPV4

	uint8_t ipv4_interfaces_nr;
	struct _ipv4InterfaceEntries *ipv4_interfaces;
	// List of interfaces with at least one
	// IPv4 assigned
};

////////////////////////////////////////////////////////////////////////////////
// IPv6 type TLV associated structures ("Section 6.4.25")
////////////////////////////////////////////////////////////////////////////////
struct _ipv6Entries {
#define IPV6_TYPE_UNKNOWN (0)
#define IPV6_TYPE_DHCP    (1)
#define IPV6_TYPE_STATIC  (2)
#define IPV6_TYPE_SLAAC   (3)
	uint8_t type;		// One of the values from above

	uint8_t ipv6_address[16];	// IPv6 address associated to the interface

	uint8_t ipv6_address_origin[16];	// If type == IPV6_TYPE_DHCP, this field
	// contains the IPv6 address of the DHCPv6
	// server.
	// If type == IPV6_TYPE_SLAAC, this field
	// contains the IPv6 address of the router
	// that provided the SLAAC address.
	// In any other case this field is set to
	// all zeros.
};
struct _ipv6InterfaceEntries {
	uint8_t mac_address[6];	// MAC address of the interface whose IPv4s
	// are going to be reported.
	//
	//   NOTE: The standard says it can also
	//   be an AL MAC address instead of an
	//   interface MAC address.
	//   In that case I guess *all* IPv4s of
	//   the device (no matter the interface
	//   they are "binded" to) are reported.

	uint8_t ipv6_link_local_address[16];
	// IPv6 link local address corresponding to
	// this interface

	uint8_t ipv6_nr;
	struct _ipv6Entries *ipv6;	// List of IPv4s associated to this
	// interface
};
struct ipv6TypeTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_IPV6

	uint8_t ipv6_interfaces_nr;
	struct _ipv6InterfaceEntries *ipv6_interfaces;
	// List of interfaces with at least one
	// IPv6 assigned
};

////////////////////////////////////////////////////////////////////////////////
// Push button generic PHY event notification TLV associated structures
// ("Section 6.4.26")
////////////////////////////////////////////////////////////////////////////////
struct pushButtonGenericPhyEventNotificationTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_GENERIC_PHY_EVENT_NOTIFICATION

	uint8_t local_interfaces_nr;
	struct _genericPhyCommonData *local_interfaces;
	// List of local interfaces of type
	// MEDIA_TYPE_UNKNOWN for which a push button
	// configuration method has been activated on
	// the device that originates the push button
	// event notification
};

////////////////////////////////////////////////////////////////////////////////
// Profile version TLV associated structures ("Section 6.4.27")
////////////////////////////////////////////////////////////////////////////////
struct x1905ProfileVersionTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_1905_PROFILE_VERSION

#define PROFILE_1905_1   (0x00)
#define PROFILE_1905_1A  (0x01)
	uint8_t profile;		// One of the values from above
};

////////////////////////////////////////////////////////////////////////////////
// Power off interface TLV associated structures ("Section 6.4.28")
////////////////////////////////////////////////////////////////////////////////
struct _powerOffInterfaceEntries {
	uint8_t interface_address[6];	// MAC address of an interface in the
	// "power off" state

	uint16_t media_type;	// Underlaying network technology
	// One of the MEDIA_TYPE_* values

	struct _genericPhyCommonData generic_phy_common_data;
	// If 'media_type' is MEDIA_TYPE_UNKNOWN,
	// this structure contains the vendor OUI,
	// variant index and media specific
	// information of the interface
	// Otherwise, it is set to all zeros
};
struct powerOffInterfaceTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_POWER_OFF_INTERFACE

	uint8_t power_off_interfaces_nr;
	struct _powerOffInterfaceEntries *power_off_interfaces;
	// List of local interfaces in the "power
	// off" state.
};

////////////////////////////////////////////////////////////////////////////////
// Interface power change information TLV associated structures ("Section
// 6.4.29")
////////////////////////////////////////////////////////////////////////////////
struct _powerChangeInformationEntries {
	uint8_t interface_address[6];	// MAC address of an interface in the
	// "power off" state

#define POWER_STATE_REQUEST_OFF  (0x00)
#define POWER_STATE_REQUEST_ON   (0x01)
#define POWER_STATE_REQUEST_SAVE (0x02)
	uint8_t requested_power_state;	// One of the values from above
};
struct interfacePowerChangeInformationTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_INTERFACE_POWER_CHANGE_INFORMATION

	uint8_t power_change_interfaces_nr;
	struct _powerChangeInformationEntries *power_change_interfaces;
	// List of local interfaces for which a power
	// status change is requested
};

////////////////////////////////////////////////////////////////////////////////
// Interface power change status TLV associated structures ("Section 6.4.29")
////////////////////////////////////////////////////////////////////////////////
struct _powerChangeStatusEntries {
	uint8_t interface_address[6];	// MAC address of an interface in the
	// "power off" state

#define POWER_STATE_RESULT_COMPLETED          (0x00)
#define POWER_STATE_RESULT_NO_CHANGE          (0x01)
#define POWER_STATE_RESULT_ALTERNATIVE_CHANGE (0x02)
	uint8_t result;		// One of the values from above
};
struct interfacePowerChangeStatusTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_INTERFACE_POWER_CHANGE_STATUS

	uint8_t power_change_interfaces_nr;
	struct _powerChangeStatusEntries *power_change_interfaces;
	// List of local interfaces whose power status
	// change operation result is being reported
};

////////////////////////////////////////////////////////////////////////////////
// L2 neighbor device TLV associated structures ("Section 6.4.31")
////////////////////////////////////////////////////////////////////////////////
struct _l2NeighborsEntries {
	uint8_t l2_neighbor_mac_address[6];	// MAC address of remote interface
	// sharing the same L2 medium

	uint16_t behind_mac_addresses_nr;
	 uint8_t(*behind_mac_addresses)[6];	// List of MAC addresses the remote
	// device (owner of the remote
	// interface) "knows" and that are
	// not visible on this interface.
	// TODO: Define better !!!
};
struct _l2InterfacesEntries {
	uint8_t local_mac_address[6];	// MAC address of the local interface whose
	// L2 neighbors are going to be reported

	uint16_t l2_neighbors_nr;
	struct _l2NeighborsEntries *l2_neighbors;
	// List of neighbors that share the same L2
	// medium as the local interface
};
struct l2NeighborDeviceTLV {
	uint8_t tlv_type;		// Must always be set to
	// TLV_TYPE_L2_NEIGHBOR_DEVICE

	uint8_t local_interfaces_nr;
	struct _l2InterfacesEntries *local_interfaces;
	// List of interfaces with at least one
	// IPv4 assigned
};



////////////////////////////////////////////////////////////////////////////////
// Main API functions
////////////////////////////////////////////////////////////////////////////////

// This function receives a pointer to a stream of bytes representing a 1905
// TLV according to "Section 6.4"
//
// It then returns a pointer to a structure whose fields have already been
// filled with the appropiate values extracted from the parsed stream.
//
// The actual type of the returned pointer structure depends on the value of
// the first byte pointed by "packet_stream" (ie. the "Type" field of the TLV):
//
//   TLV_TYPE_END_OF_MESSAGE                  -->  struct endOfMessageTLV *
//   TLV_TYPE_VENDOR_SPECIFIC                 -->  struct vendorSpecificTLV *
//   TLV_TYPE_AL_MAC_ADDRESS_TYPE             -->  struct alMacAddressTypeTLV *
//   TLV_TYPE_MAC_ADDRESS_TYPE                -->  struct macAddressTypeTLV *
//   TLV_TYPE_DEVICE_INFORMATION_TYPE         -->  struct deviceInformationTypeTLV *
//   TLV_TYPE_DEVICE_BRIDGING_CAPABILITIES    -->  struct deviceBridgingCapabilityTLV *
//   TLV_TYPE_NON_1905_NEIGHBOR_DEVICE_LIST   -->  struct non1905NeighborDeviceListTLV *
//   TLV_TYPE_NEIGHBOR_DEVICE_LIST            -->  struct neighborDeviceListTLV *
//   TLV_TYPE_LINK_METRIC_QUERY               -->  struct linkMetricQueryTLV *
//   TLV_TYPE_TRANSMITTER_LINK_METRIC         -->  struct transmitterLinkMetricTLV *
//   TLV_TYPE_RECEIVER_LINK_METRIC            -->  struct receiverLinkMetricTLV *
//   TLV_TYPE_LINK_METRIC_RESULT_CODE         -->  struct linkMetricResultCodeTLV *
//   TLV_TYPE_SEARCHED_ROLE                   -->  struct searchedRoleTLV *
//   TLV_TYPE_AUTOCONFIG_FREQ_BAND            -->  struct autoconfigFreqBandTLV *
//   TLV_TYPE_SUPPORTED_ROLE                  -->  struct supportedRoleTLV *
//   TLV_TYPE_SUPPORTED_FREQ_BAND             -->  struct supportedFreqBandTLV *
//   TLV_TYPE_WSC                             -->  struct wscTLV *
//   TLV_TYPE_PUSH_BUTTON_EVENT_NOTIFICATION  -->  struct pushButtonEventNotificationTLV *
//   TLV_TYPE_PUSH_BUTTON_JOIN_NOTIFICATION   -->  struct pushButtonJoinNotificationTLV *
//
// If an error was encountered while parsing the stream, a NULL pointer is
// returned instead.
// Otherwise, the returned structure is dynamically allocated, and once it is
// no longer needed, the user must call the "free_1905_TLV_structure()" function
//
uint8_t *parse_1905_TLV_from_packet(uint8_t *packet_stream);

// This is the opposite of "parse_1905_TLV_from_packet()": it receives a
// pointer to a TLV structure and then returns a pointer to a buffer which:
//   - is a packet representation of the TLV
//
// "memory_structure" must point to a structure of one of the types returned by
// "parse_1905_TLV_from_packet()"
//
// If there is a problem this function returns NULL, otherwise the returned
// buffer must be later freed by the caller (it is a regular, non-nested buffer,
// so you just need to call "free()").
//
// Note that the input structure is *not* freed. You still need to later call
// "free_1905_TLV_structure()"
//
uint8_t *forge_1905_TLV_from_structure(uint8_t *memory_structure);

////////////////////////////////////////////////////////////////////////////////
// Utility API functions
////////////////////////////////////////////////////////////////////////////////

// This function receives a pointer to a TLV structure and then traverses it
// and all nested structures, calling "free()" on each one of them
//
// "memory_structure" must point to a structure of one of the types returned by
// "parse_1905_TLV_from_packet()"
//
void free_1905_TLV_structure(uint8_t *memory_structure, bool all);

// 'forge_1905_TLV_from_structure()' returns a regular buffer which can be freed
// using this macro defined to be FREE
//
#define  free_1905_TLV_packet  FREE

// This function returns '0' if the two given pointers represent TLV structures
// of the same type and they contain the same data
//
// "memory_structure_1" and "memory_structure_2" must point (each) to a
// structure of one of the types returned by "parse_1905_TLV_from_packet()"
//
uint8_t compare_1905_TLV_structures(uint8_t *memory_structure_1, uint8_t *memory_structure_2);

// Use this function for debug purposes. It turns a TLV_TYPE_* variable into its
// string representation.
//
// Example: TLV_TYPE_AL_MAC_ADDRESS_TYPE --> "TLV_TYPE_AL_MAC_ADDRESS_TYPE"
//
// Return "Unknown" if the provided type does not exist.
//
char *convert_1905_TLV_type_to_string(uint8_t tlv_type);

char *convert_band_to_string(uint8_t freq_band);
bool get_freq_band_from_media_type(uint16_t media_type, uint8_t *freq_band);

#endif
