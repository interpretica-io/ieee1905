#CC = gcc
CFLAGS += -I. -I../.. -O2 -Wall -g

I1905_EXTMODULE = map2.so
OBJS = map2.o

all: $(I1905_EXTMODULE)

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c $< -o $@

$(I1905_EXTMODULE): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -shared \
		-Wl,-soname,$@ -o $@ $^

clean:
	rm -f *.o *.so*
