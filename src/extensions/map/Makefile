#CC = gcc
CFLAGS += -I. -I../.. -O2 -Wall -g -Werror

I1905_EXTMODULE = map.so
OBJS = map2.o \
       map_module.o

all: $(I1905_EXTMODULE) libmaputil.so

UTIL-OBJS = maputil.o

ifneq (,$(findstring DYNAMIC_CNTLR_SYNC_CONFIG,$(CFLAGS)))
UTIL-OBJS += cntlrsync.o
endif

libmaputil.so: $(UTIL-OBJS)
	$(CC) -shared -Wl,-soname,libmaputil.so $^ -o $@

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

$(I1905_EXTMODULE): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared \
		-Wl,-soname,$@ -o $@ $^

clean:
	rm -f *.o *.so*
