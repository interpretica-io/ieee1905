EXECS = ieee1905d
CFLAGS+=-I. -D_GNU_SOURCE
CFLAGS+= -g -Wall
CFLAGS += -I/usr/include/libnl3

OBJS =  cmdu_input.o  \
	cmdu_output.o \
	config.o \
	cryptutil.o \
	i1905.o \
	i1905_dm.o \
	i1905_al.o \
	i1905_wsc.o \
	i1905_extension.o \
	i1905_ubus.o \
	i1905_netlink.o \
	main.o \
	debug.o \
	timer.o \
	util.o \
	cmdu_ackq.o \
	cmduqueue.o \
	cmdufrag.o \
	neigh.o \
	worker.o

LIBOBJS = cmdu.o \
	i1905_wsc.o \
	cryptutil.o \
	util.o

LIBS = -lubus -lubox -ljson-c -lblobmsg_json -luci -pthread
LIBS += -leasy
LIBS += -lwifi-6
LIBS += -rdynamic -ldl
LIBS += -lnl-3 -lnl-genl-3 -lnl-route-3
LIBS += -lssl -lcrypto


extmod_subdirs ?= $(wildcard extensions/*)
extmod_sofile = $(wildcard $(d)/*.so)
extmod_files = $(foreach d, $(extmod_subdirs), $(extmod_sofile))
LIBS += -rdynamic -ldl



.PHONY: all clean tests

all: libmidgen.so ieee1905d libieee1905.so extmods tests

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

libieee1905.so: $(LIBOBJS)
	$(CC) -shared -Wl,-soname,libieee1905.so $^ -o $@ $(LIBS) -L. -lmidgen

libmidgen.so: midgen.o
	$(CC) -shared -Wl,-soname,libmidgen.so $^ -o $@ -pthread -lrt


ieee1905d: $(OBJS)
	$(CC) $(LDFLAGS) -L. -o $@ $^ $(LIBS) -lmidgen -lieee1905


extmods:
	@echo "$(extmod_subdirs)"
	for i in $(extmod_subdirs); do [ -d $$i ] && $(MAKE) -C $$i all; done

tests:
	$(MAKE) -C tests all

clean:
	rm -f *.o *.so $(EXECS)
	for i in $(extmod_subdirs); do [ -d $$i ] && $(MAKE) -C $$i clean; done
	$(MAKE) -C tests clean

