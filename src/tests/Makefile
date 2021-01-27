
CC = gcc
CFLAGS += -g -Wall -I../extmodules/map
LDFLAGS += -L../extmodules/map

LIBS = -lubox -lubus -ljson-c -lblobmsg_json -luci -leasy -lwifi-6
#LIBS += -lnl-3 -lnl-route-3


all: mapclient

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

mapclient: mapclient.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

clean:
	rm *.o mapclient

.PHONY: clean
