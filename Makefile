CC ?= cc
CFLAGS ?= -O2
override CFLAGS += -Wall -Wextra -std=c11
LDLIBS = -lm -lpthread -lvulkan -lllama

all: silicon_hc silicon_hcctl

silicon_hc: src/silicon_hc.c src/silicon_hc.h
	$(CC) $(CFLAGS) -Isrc -o $@ src/silicon_hc.c $(LDLIBS)

silicon_hcctl: src/silicon_hcctl.c
	$(CC) $(CFLAGS) -o $@ src/silicon_hcctl.c

clean:
	rm -f silicon_hc silicon_hcctl

.PHONY: all clean
