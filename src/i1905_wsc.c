/*
 * i1905_wsc.c - implements IEEE-1905 WSC CMDUs
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * Author: anjan.chanda@iopsys.eu
 *
 * See LICENSE file for license related information.
 *
 */


#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "util.h"
#include "bufutil.h"

#include "cryptutil.h"
#include "i1905_wsc.h"

struct wsc_key {
	uint8_t *key;
	uint32_t keylen;
	uint8_t nonce[16];
	uint8_t macaddr[6];
};


#if 0
struct wsc_context {
	union {
		enum { SEND_M1, RECV_M2 } e;
		enum { RECV_M1, SEND_M2 } r;
	} state;

	uint8_t uuid[16];
	uint8_t macaddr[6];
	uint8_t nonce[16];

	uint8_t *last_msg;
	uint8_t *last_msglen;
};
#endif

#if 0
struct mdata {
	union {
		struct input {
			uint8_t ssid[64];
			uint8_t network_key[64];
			uint16_t auth_types;
			uint16_t enc_types;
			uint8_t macaddr[6];
			uint8_t band;
			uint8_t mapie;
		} input;

		struct output {
			uint8_t ssid[64];
			uint8_t network_key[64];
			uint16_t auth_types;
			uint16_t enc_types;
			uint8_t mapie;
			uint8_t bssid[6];
			uint8_t band;
		} output;
	};
};
#endif


#define bufptr_put_u8(b, v)		\
do {					\
	*b = (uint8_t)v;		\
	b += 1;				\
} while(0)


#define bufptr_put_be16(_b, v)		\
do {					\
	buf_put_be16(_b, v);		\
	_b += 2;			\
} while(0)


#define bufptr_put_be32(_b, v)		\
do {					\
	buf_put_be32(_b, v);		\
	_b += 4;			\
} while(0)


#define bufptr_put(b, v, s)		\
do {					\
	memcpy(b, v, s);		\
	b += s;				\
} while(0)


#define bufptr_get(b, v, s)		\
do {					\
	memcpy(v, b, s);		\
	b += s;				\
} while(0)



#define AES_BLOCK_SIZE		16
#define SHA256_MAC_LEN		32

#define WPS_AUTHKEY_LEN		32
#define WPS_KEYWRAPKEY_LEN	16
#define WPS_EMSK_LEN		32

void wps_kdf(const uint8_t *key, const uint8_t *label_prefix,
	     size_t label_prefix_len, const char *label, uint8_t *res,
	     size_t res_len)
{

	uint8_t i_buf[4], key_bits[4];
	const uint8_t *addr[4];
	size_t len[4];
	int i, iter;
	uint8_t hash[SHA256_MAC_LEN], *opos;
	size_t left;

	buf_put_be32(key_bits, res_len * 8);

	addr[0] = i_buf;
	len[0] = sizeof(i_buf);
	addr[1] = label_prefix;
	len[1] = label_prefix_len;
	addr[2] = (const uint8_t *) label;
	len[2] = strlen(label);
	addr[3] = key_bits;
	len[3] = sizeof(key_bits);

	iter = (res_len + SHA256_MAC_LEN - 1) / SHA256_MAC_LEN;
	opos = res;
	left = res_len;

	for (i = 1; i <= iter; i++) {
		buf_put_be32(i_buf, i);
		PLATFORM_HMAC_SHA256(key, SHA256_MAC_LEN, 4, addr, len, hash);
		if (i < iter) {
			memcpy(opos, hash, SHA256_MAC_LEN);
			opos += SHA256_MAC_LEN;
			left -= SHA256_MAC_LEN;
		} else
			memcpy(opos, hash, left);
	}
}

uint8_t wsc_get_message_type(uint8_t *m, uint16_t m_size)
{
	uint8_t *p = m;

	while (abs(p - m) < m_size) {
		uint16_t attr_type;
		uint16_t attr_len;
		uint8_t msg_type;

		attr_type = buf_get_be16(p);
		p += 2;
		attr_len = buf_get_be16(p);
		p += 2;


		switch (attr_type) {
		case ATTR_MSG_TYPE:
			if (attr_len != 1) {
				fprintf(stderr,
					"Incorrect length (%d) for ATTR_MSG_TYPE\n", attr_len);
				return -EINVAL;
			}
			bufptr_get(p, &msg_type, 1);
			return msg_type;
		default:
			break;
		}

		p += attr_len;
	}

	return 0xff;
}

int wsc_build_m1(const char *ifname, uint8_t **m1, uint16_t *m1_size, void **key,
		 struct wps_data *in)
{
	uint8_t oui[4] = { 0x00, 0x50, 0xf2, 0x00 };
	const char *serial_number = "00000000";
	const char *model_number = "00000000";
	const char *uuid = "0000000000000000";
	const char *manufacturer = "Unknown";
	const char *device_name = "Unknown";
	const char *model = "Unknown";
	uint32_t os_version = 0x00000001;
	struct wsc_key *private_key;
	uint8_t nonce_e[16];
	uint8_t *buf;
	uint8_t *p;


	//TODO: pass m1 and key buffer and use them.

	if (!ifname || !m1 || !m1_size || !key || !in) {
		fprintf(stderr, "%s(): invalid args!\n", __func__);
		return -EINVAL;
	}

	buf = calloc(1000, sizeof(uint8_t));
	if (!buf)
		return -ENOMEM;

	p = buf;

	/* version */
	bufptr_put_be16(p, ATTR_VERSION);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, 0x10);


	/* message type */
	bufptr_put_be16(p, ATTR_MSG_TYPE);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, WPS_M1);


	/* uuid-e */
	bufptr_put_be16(p, ATTR_UUID_E);
	bufptr_put_be16(p, 16);
	bufptr_put(p, uuid, 16);


	/* macaddress */
	bufptr_put_be16(p, ATTR_MAC_ADDR);
	bufptr_put_be16(p, 6);
	bufptr_put(p, in->macaddr, 6);


	/* enrollee nonce */
	get_random_bytes(16, nonce_e);
	bufptr_put_be16(p, ATTR_ENROLLEE_NONCE);
	bufptr_put_be16(p, 16);
	bufptr_put(p, nonce_e, 16);


	/* public key */
	uint8_t *priv, *pub;
	uint16_t priv_len = 0, pub_len = 0;

	PLATFORM_GENERATE_DH_KEY_PAIR(&priv, &priv_len, &pub, &pub_len);
	fprintf(stderr, "M1 plen|%d| publen|%d|\n", priv_len, pub_len);

	bufptr_put_be16(p, ATTR_PUBLIC_KEY);
	bufptr_put_be16(p, pub_len);
	bufptr_put(p, pub, pub_len);

	private_key = calloc(1, sizeof(*private_key));
	if (!private_key) {
		fprintf(stderr, "-ENOMEM\n");
		return -ENOMEM;
	}

	private_key->key = calloc(priv_len, sizeof(uint8_t));
	if (!private_key->key) {
		free(private_key);
		fprintf(stderr, "-ENOMEM\n");
		return -ENOMEM;
	}
	private_key->keylen = priv_len;
	if (priv_len > 0)
		memcpy(private_key->key, priv, priv_len);

	memcpy(private_key->macaddr, in->macaddr, 6);
	memcpy(private_key->nonce, nonce_e, 16);
	free(pub);
	free(priv);

	/* authentication type flags */
	bufptr_put_be16(p, ATTR_AUTH_TYPE_FLAGS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, in->auth_types);


	/* encryption type flags */
	bufptr_put_be16(p, ATTR_ENCR_TYPE_FLAGS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, in->enc_types);


	/* connection type flags */
	bufptr_put_be16(p, ATTR_CONN_TYPE_FLAGS);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, WPS_CONN_ESS);


	/* configuration methods */
	bufptr_put_be16(p, ATTR_CONFIG_METHODS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_CONFIG_PHY_PUSHBUTTON | WPS_CONFIG_VIRT_PUSHBUTTON);


	/* wps state */
	bufptr_put_be16(p, ATTR_WPS_STATE);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, WPS_STATE_NOT_CONFIGURED);


	/* manufacturer */
	bufptr_put_be16(p, ATTR_MANUFACTURER);
	bufptr_put_be16(p, strlen(manufacturer));
	bufptr_put(p, manufacturer, strlen(manufacturer));


	/* model name */
	bufptr_put_be16(p, ATTR_MODEL_NAME);
	bufptr_put_be16(p, strlen(model));
	bufptr_put(p, model, strlen(model));


	/* model number */
	bufptr_put_be16(p, ATTR_MODEL_NUMBER);
	bufptr_put_be16(p, strlen(model_number));
	bufptr_put(p, model_number, strlen(model_number));


	/* serial number */
	bufptr_put_be16(p, ATTR_SERIAL_NUMBER);
	bufptr_put_be16(p, strlen(serial_number));
	bufptr_put(p, serial_number, strlen(serial_number));


	/* primary device type */
	bufptr_put_be16(p, ATTR_PRIMARY_DEV_TYPE);
	bufptr_put_be16(p, 8);
	bufptr_put_be16(p, WPS_DEV_NETWORK_INFRA);
	bufptr_put(p, oui, 4);
	bufptr_put_be16(p, WPS_DEV_NETWORK_INFRA_ROUTER);


	/* device name */
	bufptr_put_be16(p, ATTR_DEV_NAME);
	bufptr_put_be16(p, strlen(device_name));
	bufptr_put(p, device_name, strlen(device_name));


	/* rf bands */
	bufptr_put_be16(p, ATTR_RF_BANDS);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, in->band);


	/* association state */
	bufptr_put_be16(p, ATTR_ASSOC_STATE);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_ASSOC_NOT_ASSOC);


	/* device password id */
	bufptr_put_be16(p, ATTR_DEV_PASSWORD_ID);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, DEV_PW_PUSHBUTTON);


	/* config error */
	bufptr_put_be16(p, ATTR_CONFIG_ERROR);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_CFG_NO_ERROR);


	/* os version */
	bufptr_put_be16(p, ATTR_OS_VERSION);
	bufptr_put_be16(p, 4);
	bufptr_put_be32(p, 0x80000000 | os_version);


	/* version2 - vendor extension */
	bufptr_put_be16(p, ATTR_VENDOR_EXTENSION);
	bufptr_put_be16(p, 6);
	bufptr_put_be16(p, WPS_CFG_NO_ERROR);
	bufptr_put_u8(p, WFA_VENDOR_ID_1);
	bufptr_put_u8(p, WFA_VENDOR_ID_2);
	bufptr_put_u8(p, WFA_VENDOR_ID_3);
	bufptr_put_u8(p, WFA_ELEM_VERSION2);
	bufptr_put_u8(p, 1);
	bufptr_put_u8(p, WPS_VERSION);


	*m1 = buf;
	*m1_size = abs(p - buf);
	*key = private_key;

	return 0;
}

int wsc_process_m1(uint8_t *m1, uint16_t m1_size, uint8_t *radio_macaddr, uint8_t *radio_band)
{
	uint8_t *buffer;
	uint8_t *p;


	fprintf(stderr, "%s -------------->\n", __func__);

	p = m1;
	while (abs(p - m1) < m1_size) {
		uint16_t attr_type;
		uint16_t attr_len;

		attr_type = buf_get_be16(p);
		p += 2;
		attr_len = buf_get_be16(p);
		p += 2;

		switch (attr_type) {
		case ATTR_MAC_ADDR:
			if (attr_len != 6)
				return -EINVAL;
			memcpy(radio_macaddr, p, 6);
			break;
		case ATTR_RF_BANDS:
			*radio_band = *p;
			break;
		default:
			break;
		}

		p += attr_len;
	}

	return 0;
}

int wsc_build_m2(uint8_t *m1, uint16_t m1_size, uint8_t **m2, uint16_t *m2_size,
	         /* struct wps_data *in, */ struct wps_credential *cred)
{
	uint8_t *buffer;
	uint8_t *p;

	int i;

	uint8_t *m1_macaddr = NULL;
	uint8_t m1_macaddr_present = 0;
	uint8_t *m1_nonce = NULL;
	uint8_t m1_nonce_present = 0;
	uint8_t *m1_pubkey = NULL;
	uint8_t m1_pubkey_present = 0;
	uint16_t m1_pubkey_len = 0;
	uint8_t m1_rf_band = WPS_RF_24GHZ;	// TODO: wsc_process_m1() at registrar

	uint8_t *local_privkey;
	uint16_t local_privkey_len;

	uint8_t authkey[WPS_AUTHKEY_LEN];
	uint8_t keywrapkey[WPS_KEYWRAPKEY_LEN];
	uint8_t emsk[WPS_EMSK_LEN];

	uint8_t uuid[16] = {0};
	uint8_t nonce_r[16];
	//uint8_t m2_mac[6] = {0};

	uint8_t oui[4] = { 0x00, 0x50, 0xf2, 0x00 };
	const char *manufacturer = "Unknown";
	const char *serial_number = "00000000";
	const char *model_number = "00000000";
	const char *device_name = "Unknown";
	uint32_t os_version = 0x00000001;
	const char *model = "Unknown";
	//uint16_t auth_types;



	p = m1;

	if (!cred) {
		fprintf(stderr, "%s: cred = NULL\n", __func__);
		return -EINVAL;
	}

	//if (cred && cred->macaddr)
		//memcpy(m2_mac, cred->macaddr, 6);

	while (abs(p - m1) < m1_size) {
		uint16_t attr_type;
		uint16_t attr_len;

		attr_type = buf_get_be16(p);
		p += 2;
		attr_len = buf_get_be16(p);
		p += 2;


		switch (attr_type) {
		case ATTR_MAC_ADDR:
			if (attr_len != 6) {
				fprintf(stderr, "Incorrect length (%d) for ATTR_MAC_ADDR\n", attr_len);
				return -EINVAL;
			}
			m1_macaddr = p;
			m1_macaddr_present = 1;
			break;
		case ATTR_ENROLLEE_NONCE:
			if (attr_len != 16) {
				fprintf(stderr, "Incorrect length (%d) for ATTR_ENROLLEE_NONCE\n", attr_len);
				return -EINVAL;
			}
			m1_nonce = p;
			m1_nonce_present = 1;
			break;
		case ATTR_PUBLIC_KEY:
			m1_pubkey_len = attr_len;
			m1_pubkey = p;
			m1_pubkey_present = 1;
			break;
		case ATTR_RF_BANDS:
			m1_rf_band = *p;
			break;
		default:
			break;
		}

		p += attr_len;
	}

	if (!m1_pubkey_present || !m1_nonce_present || !m1_macaddr_present ||
	    !m1_rf_band) {

		fprintf(stderr, "Required attr in M1 not present!\n");
		return -1;
	}

	buffer = calloc(1000, sizeof(uint8_t));
	if (!buffer) {
		fprintf(stderr, "-ENOMEM\n");
		return -ENOMEM;
	}

	p = buffer;

	/* version */
	bufptr_put_be16(p, ATTR_VERSION);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, 0x10);

	/* message type */
	bufptr_put_be16(p, ATTR_MSG_TYPE);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, WPS_M2);

	/* enrollee nonce */
	bufptr_put_be16(p, ATTR_ENROLLEE_NONCE);
	bufptr_put_be16(p, 16);
	bufptr_put(p, m1_nonce, 16);

	/* registrar nonce */
	get_random_bytes(16, nonce_r);
	bufptr_put_be16(p, ATTR_REGISTRAR_NONCE);
	bufptr_put_be16(p, 16);
	bufptr_put(p, nonce_r, 16);

	/* uuid-r */
	bufptr_put_be16(p, ATTR_UUID_R);
	bufptr_put_be16(p, 16);
	bufptr_put(p, uuid, 16);


	/* public key */
	{
		uint8_t *priv, *pub;
		uint16_t priv_len = 0, pub_len = 0;

		PLATFORM_GENERATE_DH_KEY_PAIR(&priv, &priv_len, &pub, &pub_len);
		fprintf(stderr, "plen|%d|, publen|%d|\n", priv_len, pub_len);

		bufptr_put_be16(p, ATTR_PUBLIC_KEY);
		bufptr_put_be16(p, pub_len);
		bufptr_put(p, pub, pub_len);

		// We will use it later... save it.
		local_privkey = priv;
		local_privkey_len = priv_len;
		free(pub);
	}

	/* derive keys - authkey, keywrapkey and emsk */
	{
		uint8_t *shared_secret;
		uint16_t shared_secret_len;
		const uint8_t *addr[3];
		size_t len[3];
		uint8_t dhkey[SHA256_MAC_LEN];
		uint8_t kdk[SHA256_MAC_LEN];
		uint8_t keys[WPS_AUTHKEY_LEN + WPS_KEYWRAPKEY_LEN + WPS_EMSK_LEN];

		/* DH shared secret = enrollee's public key from M1 +  private
		 * key (generated above).
		 *
		 * The enrollee after receiving M2, will obtain the same DH shared
		 * secret using its private key and our public key (sent in M2).
		 */
		PLATFORM_COMPUTE_DH_SHARED_SECRET(&shared_secret,
						  &shared_secret_len,
						  m1_pubkey,
						  m1_pubkey_len,
						  local_privkey,
						  local_privkey_len);

		/* dhkey = SHA-256 digest of the DH shared secret. */
		addr[0] = shared_secret;
		len[0] = shared_secret_len;

		PLATFORM_SHA256(1, addr, len, dhkey);

		/* Derive KDK -
		 *
		 * KDK = HMAC-SHA-256_DHKey (N1 || EnrolleeMAC || N2), where
		 *  N1 is enrollee's nonce from M1,
		 *  N2 is registrar's nonce generated above.
		 *
		 */

		/* Compute HMAC of the following using 'dhkey' -
		 *    the enrollee's nonce from M1,
		 *    the enrolle MAC address from M1, and
		 *    the our nonce generated above.
		 */
		addr[0] = m1_nonce;
		addr[1] = m1_macaddr;
		addr[2] = nonce_r;
		len[0] = 16;
		len[1] = 6;
		len[2] = 16;

		PLATFORM_HMAC_SHA256(dhkey, SHA256_MAC_LEN, 3, addr, len, kdk);

		wps_kdf(kdk, NULL, 0, "Wi-Fi Easy and Secure Key Derivation",
			keys, sizeof(keys));

		memcpy(authkey, keys, WPS_AUTHKEY_LEN);
		memcpy(keywrapkey, keys + WPS_AUTHKEY_LEN, WPS_KEYWRAPKEY_LEN);
		memcpy(emsk, keys + WPS_AUTHKEY_LEN + WPS_KEYWRAPKEY_LEN, WPS_EMSK_LEN);

		fprintf(stderr, "WPS keys: \n");
		bufprintf(m1_pubkey, m1_pubkey_len, "Enrollee public key");
		/* bufprintf(local_privkey, local_privkey_len, "Registrar private key"); */
		/* bufprintf(shared_secret, shared_secret_len, "DH Shared secret"); */
		bufprintf(dhkey, 32, "DH Key");
		bufprintf(m1_nonce, 16, "Nonce-E");
		bufprintf(nonce_r, 16, "Nonce-R");
		bufprintf(kdk, 32, "KDK");
		bufprintf(authkey, WPS_AUTHKEY_LEN, "WPS authkey");
		bufprintf(keywrapkey, WPS_KEYWRAPKEY_LEN, "WPS keywrapkey");
		bufprintf(emsk, WPS_EMSK_LEN, "WPS emsk");

		free(shared_secret);
	}


	/* authentication type flags */
	bufptr_put_be16(p, ATTR_AUTH_TYPE_FLAGS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, cred->auth_type);

	/* encryption type flags */
	bufptr_put_be16(p, ATTR_ENCR_TYPE_FLAGS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, cred->enc_type);

	/* connection types */
	bufptr_put_be16(p, ATTR_CONN_TYPE_FLAGS);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, WPS_CONN_ESS);

	/* configuration methods */
	bufptr_put_be16(p, ATTR_CONFIG_METHODS);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_CONFIG_PHY_PUSHBUTTON | WPS_CONFIG_VIRT_PUSHBUTTON);

	/* manufacturer */
	bufptr_put_be16(p, ATTR_MANUFACTURER);
	bufptr_put_be16(p, strlen(manufacturer));
	bufptr_put(p, manufacturer, strlen(manufacturer));

	/* model name */
	bufptr_put_be16(p, ATTR_MODEL_NAME);
	bufptr_put_be16(p, strlen(model));
	bufptr_put(p, model, strlen(model));

	/* model number */
	bufptr_put_be16(p, ATTR_MODEL_NUMBER);
	bufptr_put_be16(p, strlen(model_number));
	bufptr_put(p, model_number, strlen(model_number));

	/* serial number */
	bufptr_put_be16(p, ATTR_SERIAL_NUMBER);
	bufptr_put_be16(p, strlen(serial_number));
	bufptr_put(p, serial_number, strlen(serial_number));

	/* primary device type */
	bufptr_put_be16(p, ATTR_PRIMARY_DEV_TYPE);
	bufptr_put_be16(p, 8);
	bufptr_put_be16(p, WPS_DEV_NETWORK_INFRA);
	bufptr_put(p, oui, 4);
	bufptr_put_be16(p, WPS_DEV_NETWORK_INFRA_ROUTER);

	/* device name */
	bufptr_put_be16(p, ATTR_DEV_NAME);
	bufptr_put_be16(p, strlen(device_name));
	bufptr_put(p, device_name, strlen(device_name));

	/* rf bands */
	bufptr_put_be16(p, ATTR_RF_BANDS);
	bufptr_put_be16(p, 1);
	bufptr_put_u8(p, cred->band);

	/* association state */
	bufptr_put_be16(p, ATTR_ASSOC_STATE);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_ASSOC_CONN_SUCCESS);

	/* configuration error */
	bufptr_put_be16(p, ATTR_CONFIG_ERROR);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, WPS_CFG_NO_ERROR);

	/* device password id */
	bufptr_put_be16(p, ATTR_DEV_PASSWORD_ID);
	bufptr_put_be16(p, 2);
	bufptr_put_be16(p, DEV_PW_PUSHBUTTON);

	/* os version */
	bufptr_put_be16(p, ATTR_OS_VERSION);
	bufptr_put_be16(p, 4);
	bufptr_put_be32(p, 0x80000000 | os_version);

	/* version2 - inside vendor extension */
	bufptr_put_be16(p, ATTR_VENDOR_EXTENSION);
	bufptr_put_be16(p, 6);
	bufptr_put_u8(p, WFA_VENDOR_ID_1);
	bufptr_put_u8(p, WFA_VENDOR_ID_2);
	bufptr_put_u8(p, WFA_VENDOR_ID_3);
	bufptr_put_u8(p, WFA_ELEM_VERSION2);
	bufptr_put_u8(p, 1);
	bufptr_put_u8(p, WPS_VERSION);


	/* encrypted settings */
	{
		//char *ssid;
		//char *key;
		//int ssidlen, keylen;

		uint8_t plain[200];
		uint8_t hash[SHA256_MAC_LEN];
		uint8_t *iv_start;
		uint8_t *data_start;
		uint8_t num_pad_bytes;
		uint8_t *r;

		const uint8_t *addr[1];
		size_t len[1];

		//ssid = (char *)cred->ssid;
		//key = (char *)cred->key;
		//ssidlen = strlen(ssid);		// FIXME
		//keylen = strlen(key);

		r = plain;

		/* ssid */
		bufptr_put_be16(r, ATTR_SSID);
		bufptr_put_be16(r, cred->ssidlen);
		bufptr_put(r, cred->ssid, cred->ssidlen);

		/* auth type */
		bufptr_put_be16(r, ATTR_AUTH_TYPE);
		bufptr_put_be16(r, 2);
		bufptr_put_be16(r, cred->auth_type);

		/* encryption type */
		bufptr_put_be16(r, ATTR_ENCR_TYPE);
		bufptr_put_be16(r, 2);
		bufptr_put_be16(r, cred->enc_type);

		/* key */
		bufptr_put_be16(r, ATTR_NETWORK_KEY);
		bufptr_put_be16(r, cred->keylen);
		bufptr_put(r, cred->key, cred->keylen);

		/* macaddr */
		bufptr_put_be16(r, ATTR_MAC_ADDR);
		bufptr_put_be16(r, 6);
		bufptr_put(r, cred->macaddr, 6);


		/* Version2 - vendor extension */	//TODO: revisit mapie
		bufptr_put_be16(r, ATTR_VENDOR_EXTENSION);
		bufptr_put_be16(r, 9);
		bufptr_put_u8(r, WFA_VENDOR_ID_1);
		bufptr_put_u8(r, WFA_VENDOR_ID_2);
		bufptr_put_u8(r, WFA_VENDOR_ID_3);
		bufptr_put_u8(r, WFA_ELEM_VERSION2);
		bufptr_put_u8(r, 1);
		bufptr_put_u8(r, WPS_VERSION);
		bufptr_put_u8(r, WFA_MAP_EXT_ATTR); /* add multi-ap extension subelement */
		bufptr_put_u8(r, 1);
		bufptr_put_u8(r, cred->mapie);

		fprintf(stderr, "AP configuration settings --->\n");
		fprintf(stderr, "\tssid           : %s\n", cred->ssid);	// TODO: print_ssid()
		fprintf(stderr, "\tbssid          : " MACFMT "\n", MAC2STR(cred->macaddr));
		fprintf(stderr, "\tauth_type      : 0x%04x\n", cred->auth_type);
		fprintf(stderr, "\tenc_type       : 0x%04x\n", cred->enc_type);
		fprintf(stderr, "\tkey            : %s\n", cred->key);	// TODO: print_key()
		fprintf(stderr, "\tmap_extension  : 0x%02x\n", cred->mapie);

		/* compute HMAC of the settings buffer using "authkey" */
		addr[0] = plain;
		len[0] = abs(r - plain);
		PLATFORM_HMAC_SHA256(authkey, WPS_AUTHKEY_LEN, 1, addr, len, hash);

		/* append first 8 bytes of hash to settings buffer */
		bufptr_put_be16(r, ATTR_KEY_WRAP_AUTH);
		bufptr_put_be16(r, 8);
		bufptr_put(r, hash, 8);


		/* AES encrypt and add result to M2 as "ATTR_ENCR_SETTINGS" */

		/* Pad length of the message to encrypt to a multiple of
		 * AES_BLOCK_SIZE. Each padded byte must have their value equal
		 * to the number of padded bytes (PKCS#5 v2.0 pad).
		 */
		num_pad_bytes = AES_BLOCK_SIZE - (abs(r - plain) % AES_BLOCK_SIZE);
		for (i = 0; i < num_pad_bytes; i++) {
			bufptr_put_u8(r, num_pad_bytes);
		}

		/* Add "ATTR_ENCR_SETTINGS" attribute to the M2 buffer,
		 * followed by the IV and the settings data to encrypt.
		 */
		uint32_t setting_len = abs(r - plain);

		bufptr_put_be16(p, ATTR_ENCR_SETTINGS);
		bufptr_put_be16(p, AES_BLOCK_SIZE + setting_len);
		iv_start = p;
		get_random_bytes(AES_BLOCK_SIZE, p);
		p += AES_BLOCK_SIZE;
		data_start = p;
		bufptr_put(p, plain, setting_len);

		/* Encrypt the data in-place.
		 * Note that the "ATTR_ENCR_SETTINGS" attribute containes both
		 * the IV and the encrypted data.
		 */
		bufprintf(data_start, setting_len, "Cleartext AP settings");
		bufprintf(iv_start, AES_BLOCK_SIZE, "IV");

		PLATFORM_AES_ENCRYPT(keywrapkey, iv_start, data_start, setting_len);

		bufprintf(data_start, setting_len, "Encrypted AP settings");
	}

	/* authenticator */
	{
		/* Concatenate M1 and M2 (everything in the M2 buffer up to
		 * this point) and calculate the HMAC.
		 * Finally, append it to M2 as a attribute.
		 */
		uint8_t hash[SHA256_MAC_LEN];

		const uint8_t *addr[2];
		size_t len[2];

		addr[0] = m1;
		addr[1] = buffer;
		len[0] = m1_size;
		len[1] = abs(p - buffer);

		PLATFORM_HMAC_SHA256(authkey, WPS_AUTHKEY_LEN, 2, addr, len, hash);

		bufptr_put_be16(p, ATTR_AUTHENTICATOR);
		bufptr_put_be16(p, 8);
		bufptr_put(p, hash, 8);
	}

	*m2 = buffer;
	*m2_size = abs(p - buffer);

	free(local_privkey);

	return 0;
}

int wsc_process_m2(const char *ifname, void *key, uint8_t *m1, uint16_t m1_size,
		   uint8_t *m2, uint16_t m2_size, struct wps_credential *out)
{
	uint8_t *p;
	struct wsc_key *k;

	uint8_t mapie = 0;
	uint8_t ssid[33] = {0};
	uint8_t ssid_present;
	int ssidlen = 0;
	uint8_t bssid[6] = {0};
	uint8_t bssid_present;
	uint16_t auth_type = 0;
	uint8_t auth_type_present;
	uint16_t enc_type = 0;
	uint8_t enc_type_present;
	uint8_t network_key[64] = {0};
	int network_keylen = 0;
	uint8_t network_key_present;
	//uint8_t band = 0;

	uint8_t authkey[WPS_AUTHKEY_LEN];
	uint8_t keywrapkey[WPS_KEYWRAPKEY_LEN];
	uint8_t emsk[WPS_EMSK_LEN];

	uint8_t *m2_nonce = NULL;
	uint8_t m2_nonce_present;
	uint8_t *m2_pubkey = NULL;
	uint8_t m2_pubkey_present;
	uint16_t m2_pubkey_len = 0;
	uint8_t *m2_encrypted_settings = NULL;
	uint8_t m2_encrypted_settings_present;
	uint16_t m2_encrypted_settings_len = 0;
	uint8_t *m2_authenticator = NULL;
	uint8_t m2_authenticator_present;

	//uint8_t m1_nonce_present;
	/*uint8_t  *m1_pubkey; */
	//uint8_t m1_pubkey_present;
	//uint16_t m1_pubkey_len;

	uint8_t *m1_privkey;
	uint16_t m1_privkey_len;
	uint8_t *m1_macaddr;
	uint8_t *m1_nonce;



	if (!key || !m1 || m1_size == 0) {
		fprintf(stderr, "%p %p %hu\n", key, m1, m1_size);
		fprintf(stderr, "Missing m1 or key\n");
		return -1;
	}

	if (m2 == NULL || m2_size == 0) {
		fprintf(stderr, "Missing m2\n");
		return -1;
	}


	k = (struct wsc_key *)key;
	m1_privkey = k->key;
	m1_privkey_len = k->keylen;
	m1_macaddr = k->macaddr;
	m1_nonce = k->nonce;


	m2_nonce_present = 0;
	m2_pubkey_present = 0;
	m2_encrypted_settings_present = 0;
	m2_authenticator_present = 0;
	p = m2;

	while (abs(p - m2) < m2_size) {
		uint16_t attr_type;
		uint16_t attr_len;


		attr_type = buf_get_be16(p);
		p += 2;
		attr_len = buf_get_be16(p);
		p += 2;


		switch (attr_type) {
		case ATTR_REGISTRAR_NONCE:
			if (attr_len != 16) {
				fprintf(stderr,
					"Incorrect length (%d) for ATTR_REGISTRAR_NONCE\n", attr_len);
				return -EINVAL;
			}
			m2_nonce = p;
			m2_nonce_present = 1;
			break;
		case ATTR_PUBLIC_KEY:
			m2_pubkey_len = attr_len;
			m2_pubkey = p;
			m2_pubkey_present = 1;
			break;
		case ATTR_ENCR_SETTINGS:
			m2_encrypted_settings_len = attr_len;
			m2_encrypted_settings = p;
			m2_encrypted_settings_present = 1;
			break;
		case ATTR_AUTHENTICATOR:
			if (attr_len != 8) {
				fprintf(stderr,
					"Incorrect length (%d) for ATTR_AUTHENTICATOR\n", attr_len);
				return 0;
			}
			m2_authenticator = p;
			m2_authenticator_present = 1;
			break;
		default:
			break;
		}

		p += attr_len;
	}

	if (0 == m2_nonce_present ||
	    0 == m2_pubkey_present ||
	    0 == m2_encrypted_settings_present ||
	    0 == m2_authenticator_present) {

		fprintf(stderr, "Missing attributes in the received M2 message\n");
		return -EINVAL;
	}

#if 0
	m1_nonce_present = 0;
	m1_pubkey_present = 0;
	p = m1;
	while (abs(p - m1) < m1_size) {
		uint16_t attr_type;
		uint16_t attr_len;


		attr_type = buf_get_be16(p);
		p += 2;
		attr_len = buf_get_be16(p);
		p += 2;


		switch (attr_type) {
		case ATTR_ENROLLEE_NONCE:
			if (attr_len != 16) {
				fprintf(stderr,
					"Incorrect length (%d) for ATTR_ENROLLEE_NONCE\n", attr_len);
				return -EINVAL;
			}
			m1_nonce = p;
			m1_nonce_present = 1;
			break;
		case ATTR_PUBLIC_KEY:
			m1_pubkey_len = attr_len;
			//m1_pubkey = p;
			m1_pubkey_present = 1;
			break;
		case ATTR_RF_BANDS:
			band = *p;
			break;
		default:
			break;
		}

		p += attr_len;
	}


	if (0 == m1_nonce_present || 0 == m1_pubkey_present) {
		fprintf(stderr, "Missing attributes in cached M1 message\n");
		return -EINVAL;
	}
#endif

	/* derive keys - authkey, keywrapkey and emsk */
	{
		uint8_t *shared_secret;
		uint16_t shared_secret_len;
		const uint8_t *addr[3];
		size_t len[3];
		uint8_t dhkey[SHA256_MAC_LEN];
		uint8_t kdk[SHA256_MAC_LEN];
		uint8_t keys[WPS_AUTHKEY_LEN + WPS_KEYWRAPKEY_LEN + WPS_EMSK_LEN];


		PLATFORM_COMPUTE_DH_SHARED_SECRET(&shared_secret,
						  &shared_secret_len,
						  m2_pubkey,
						  m2_pubkey_len,
						  m1_privkey,
						  m1_privkey_len);

		addr[0] = shared_secret;
		len[0] = shared_secret_len;

		PLATFORM_SHA256(1, addr, len, dhkey);

		addr[0] = m1_nonce;
		addr[1] = m1_macaddr;
		addr[2] = m2_nonce;
		len[0] = 16;
		len[1] = 6;
		len[2] = 16;

		PLATFORM_HMAC_SHA256(dhkey, SHA256_MAC_LEN, 3, addr, len, kdk);

		wps_kdf(kdk, NULL, 0, "Wi-Fi Easy and Secure Key Derivation",
			keys, sizeof(keys));

		memcpy(authkey, keys, WPS_AUTHKEY_LEN);
		memcpy(keywrapkey, keys + WPS_AUTHKEY_LEN, WPS_KEYWRAPKEY_LEN);
		memcpy(emsk, keys + WPS_AUTHKEY_LEN + WPS_KEYWRAPKEY_LEN, WPS_EMSK_LEN);

		fprintf(stderr, "WPS keys: \n");
		bufprintf(m2_pubkey, m2_pubkey_len, "Registrar public key");
		/* bufprintf(m1_privkey, m1_privkey_len, "Enrollee private key"); */
		/* bufprintf(shared_secret, shared_secret_len, "DH Shared secret"); */
		bufprintf(dhkey, 32, "DH Key");
		bufprintf(m1_nonce, 16, "Nonce-E");
		bufprintf(m2_nonce, 16, "Nonce-R");
		bufprintf(kdk, 32, "KDK");
		bufprintf(authkey, WPS_AUTHKEY_LEN, "WPS authkey");
		bufprintf(keywrapkey, WPS_KEYWRAPKEY_LEN, "WPS keywrapkey");
		bufprintf(emsk, WPS_EMSK_LEN, "WPS emsk");

		free(shared_secret);
	}


	/* Verify message authentication -
	 *
	 * Concatenate M1 and M2 (excluding the last 12 bytes, where the
	 * authenticator attribute is present) and calculate the HMAC.
	 * Check it against the actual authenticator attribute value.
	 */
	{
		uint8_t hash[SHA256_MAC_LEN];
		const uint8_t *addr[2];
		size_t len[2];

		addr[0] = m1;
		addr[1] = m2;
		len[0] = m1_size;
		len[1] = m2_size - 12;

		PLATFORM_HMAC_SHA256(authkey, WPS_AUTHKEY_LEN, 2, addr, len, hash);

		if (memcmp(m2_authenticator, hash, 8)) {
			fprintf(stderr, "Message M2 authentication failed\n");
			return -1;
		}
	}

	/* Decrypt the message and check the keywrap */
	{
		uint8_t *plain;
		uint32_t plain_len;
		uint8_t m2_keywrap_present;

		plain = m2_encrypted_settings + AES_BLOCK_SIZE;
		plain_len = m2_encrypted_settings_len - AES_BLOCK_SIZE;

		bufprintf(plain, plain_len, "Encrypted AP settings");
		bufprintf(m2_encrypted_settings, AES_BLOCK_SIZE, "IV");

		PLATFORM_AES_DECRYPT(keywrapkey, m2_encrypted_settings, plain, plain_len);

		bufprintf(plain, plain_len, "Cleartext AP settings");
		plain_len -= plain[plain_len - 1];	/* remove padding */

		/* Parse contents of AP settings */
		ssid_present = 0;
		bssid_present = 0;
		auth_type_present = 0;
		enc_type_present = 0;
		network_key_present = 0;
		m2_keywrap_present = 0;
		p = plain;

		while ((uint32_t)(abs(p - plain)) < plain_len) {
			uint16_t attr_type;
			uint16_t attr_len;

			attr_type = buf_get_be16(p);
			p += 2;
			attr_len = buf_get_be16(p);
			p += 2;

			switch (attr_type) {
			case ATTR_SSID:
				if (attr_len > 32)
					break;

				memcpy(ssid, p, attr_len);
				ssidlen = attr_len;
				ssid_present = 1;
				break;
			case ATTR_AUTH_TYPE:
				auth_type = buf_get_be16(p);
				auth_type_present = 1;
				break;
			case ATTR_ENCR_TYPE:
				enc_type = buf_get_be16(p);
				enc_type_present = 1;
				break;
			case ATTR_NETWORK_KEY:
				memcpy(network_key, p, attr_len);
				network_keylen = attr_len;
				network_key_present = 1;
				break;
			case ATTR_MAC_ADDR:
				memcpy(bssid, p, attr_len);
				bssid_present = 1;
				break;
			case ATTR_KEY_WRAP_AUTH:
				{
					uint8_t *end_of_hmac;
					uint8_t hash[SHA256_MAC_LEN];
					const uint8_t *addr[1];
					size_t len[1];

					end_of_hmac = p - 4;
					addr[0] = plain;
					len[0] = abs(end_of_hmac - plain);

					PLATFORM_HMAC_SHA256(authkey, WPS_AUTHKEY_LEN, 1, addr, len, hash);

					if (memcmp(p, hash, 8)) {
						fprintf(stderr, "M2 keywrap check failed\n");
						return -1;
					}
					m2_keywrap_present = 1;
				}
				break;
			case ATTR_VENDOR_EXTENSION:
				{
					uint8_t id[3];
					uint8_t *end_of_mapie;
					uint8_t subelem;
					uint8_t len;

					// May be one or more subelements (Section 12 of WSC spec)
					end_of_mapie = p + attr_len;
					memcpy(id, p, sizeof(id));

					if (id[0] ^ WFA_VENDOR_ID_1
						|| id[1] ^ WFA_VENDOR_ID_2
						|| id[2] ^ WFA_VENDOR_ID_3) {

						//p += (attr_len - sizeof(id));
						break;
					}

#if 0	//TODO TODO
					while (p < end_of_mapie) {
						bufptr_get(p, &subelem, 1);
						bufptr_get(p, &len, 1);
						if (!(subelem ^ WFA_MAP_EXT_ATTR)) {
							/* MAP extension subelement is 1 byte */
							bufptr_get(p, &mapie, 1);
						} else {
							p += len;
						}
					}
#endif
				}
				break;
			default:
				break;
			}

			p += attr_len;
		}

		if ( (ssid_present &
		     bssid_present &
		     auth_type_present &
		     enc_type_present &
		     network_key_present &
		     m2_keywrap_present) == 0) {
			fprintf(stderr, "WSC M2 is missing settings attributes\n");
			return -1;
		}
	}

	memcpy(out->ssid, ssid, ssidlen);
	out->ssidlen = ssidlen;
	memcpy(out->key, network_key, network_keylen);
	out->keylen = network_keylen;
	out->auth_type = auth_type;
	out->enc_type = enc_type;
	out->mapie = mapie;
	memcpy(out->macaddr, bssid, 6);
	//out->output.band = band;

	return 0;
}
