CC ?= cc
CFLAGS ?= -O2
override CFLAGS += -Wall -Wextra -std=c11
LDLIBS = -lm -lpthread -lvulkan -lllama

all: silicon_hc silicon_hcctl

silicon_hc: src/silicon_hc.c src/clifford.c src/silicon_hc.h src/clifford.h
	$(CC) $(CFLAGS) -Isrc -o $@ src/silicon_hc.c src/clifford.c $(LDLIBS)

silicon_hcctl: src/silicon_hcctl.c
	$(CC) $(CFLAGS) -o $@ src/silicon_hcctl.c

tests/test_clifford: tests/test_clifford.c src/clifford.c src/clifford.h
	$(CC) $(CFLAGS) -Isrc -o $@ tests/test_clifford.c src/clifford.c -lm

tests/test_recency: tests/test_recency.c src/silicon_hc.h
	$(CC) $(CFLAGS) -Isrc -o $@ tests/test_recency.c -lm

test: tests/test_clifford tests/test_recency
	./tests/test_clifford
	./tests/test_recency

clean:
	rm -f silicon_hc silicon_hcctl tests/test_clifford tests/test_recency

.PHONY: all clean test
