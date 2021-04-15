# i1905d

[i1905d] (https://dev.iopsys.eu/iopsys/prj-unish)

## Introduction

This package implements the IEEE-1905.


## Overview


## i1905d command line options

````bash
   -h               usage
   -s <socket path> ubus socket
   -D               run as a daemon
   -c <conf-file>   specify configuration file
   -d               debug level; more 'd's mean more verbose
   -p <pidfile>     pid file path
   -o <file>        log to file
   -f               treat above file as fifo for rolling logs
````


### UCI Config

An example UCI configuration file for ieee1905:

````bash
config ieee1905 'ieee1905'
        option enabled '1'
        option extension '1'
        option macaddress 'aa:aa:aa:10:20:30'
        option registrar '2 5'

config ap
        option band '2'
        option ssid 'TestSSID.2'
        option encryption 'psk2'
        option key '1234567890'

config ap
        option band '5'
        option ssid 'TestSSID.5'
        option encryption 'psk2'
        option key '1234567890'

config al-iface
        option enabled 1
        option ifname 'br-lan'
        option type 'bridge'
````


### UBUS API


````bash
root@iopsys:~# ubus -v list i1905
'i1905' @c7d13812
        "start":{}
        "stop":{}
        "status":{}
        "info":{}
        "neighbors":{}
        "apconfig":{"ifname":"String","band":"Integer","action":"String"}
        "refresh":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
        "buildcmdu":{"type":"Integer","ifname":"String"}
````

````bash
root@iopsys:~# ubus -v list i1905.al.*
'i1905.al.eth1' @eb801e37
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.eth2' @766bd2ee
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.eth3' @6892e392
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.eth4' @2024760d
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.wl0' @5126b855
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.wl0.1' @f7195877
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.wl1' @1f88e67b
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
'i1905.al.wl1.1' @b06dcc91
        "status":{}
        "neighbors":{}
        "cmdu":{"dst":"String","src":"String","type":"Integer","mid":"Integer","data":"String"}
````

````bash
root@iopsys:~# ubus -v list i1905.extension
'i1905.extension' @d3d28211
        "load":{"name":"String"}
        "unload":{"name":"String"}
        "start":{"name":"String"}
        "stop":{"name":"String"}
        "list":{}
````


## Dependencies ##

To successfully build i1905d, the following libraries are needed:

| Dependency  		| Link                                       						| License        |
| -----------------	| ----------------------------------------------------------------			| -------------- |
| libuci      		| https://git.openwrt.org/project/uci.git     					 	| LGPL 2.1       |
| libubox     		| https://git.openwrt.org/project/libubox.git 					 	| BSD            |
| libubus     		| https://git.openwrt.org/project/ubus.git    					 	| LGPL 2.1       |
| libjson-c   		| https://s3.amazonaws.com/json-c_releases    					 	| MIT            |
| libwifi	  	| https://dev.iopsys.eu/iopsys/easy-soc-libs/tree/devel/libwifi				| GNU GPL2       |
| libnl3	  	| 											|		 |
| libblobmsg_json	|											|		 |
| libnl-genl  		|                                             					 	|                |



