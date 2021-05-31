
CC = gcc
CFLAGS += -g -Wall -I.. -I../extensions/map
LDFLAGS += -L.. -L../extensions/map

LIBS = -lubox -lubus -ljson-c -lblobmsg_json -luci -leasy -lwifi-6
LIBS += -lieee1905 -lmidgen -lmaputil
#LIBS += -lnl-3 -lnl-route-3


all: mapclient1 mapclient2

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

mapclient1: mapclient1.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

mapclient2: mapclient2.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

clean:
	rm *.o mapclient1 mapclient2

.PHONY: clean
