
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if_arp.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <arpa/inet.h>

#include <json-c/json.h>
#include <libubox/blobmsg.h>
#include <libubox/blobmsg_json.h>
#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>


#include <easy/easy.h>


#include "worker.h"
#include "bufutil.h"
#include "util.h"
#include "timer.h"
#include "config.h"
#include "cmdu.h"
#include "i1905_dm.h"
#include "i1905.h"
#include "i1905_extension.h"


// TODO: combine 3 following headers into one
#include "1905_defs.h"
#include "i1905_tlvs.h"
#include "lldp_tlvs.h"


int i1905_process_cmdu(struct i1905_interface_private *pif, struct cmdu_buff *rxf)
{

	fprintf(stderr, "%s: ----->\n", __func__);

	return 0;
}


