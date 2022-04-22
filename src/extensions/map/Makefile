#CC = gcc
CFLAGS += -I. -I../.. -O2 -Wall -g -Werror
LDFLAGS += -L.

MAP_PLUGIN = map.so
OBJS = map2.o \
       map_module.o

UTIL-OBJS = maputil.o

ifneq (,$(findstring DYNAMIC_CNTLR_SYNC_CONFIG,$(CFLAGS)))
UTIL-OBJS += cntlrsync.o
endif


all: libmaputil.so $(MAP_PLUGIN)

libmaputil.so: $(UTIL-OBJS)
	$(CC) -shared -Wl,-soname,libmaputil.so $^ -o $@

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

$(MAP_PLUGIN): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared -Wl,-soname,$@ -o $@ $^ -lmaputil

clean:
	rm -f *.o *.so*
