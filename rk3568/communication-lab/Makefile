CC = aarch64-linux-gnu-gcc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic -Werror
LDFLAGS ?= -static
APPS = uart_loop spi_loop sh3001_read can_observe

all: $(APPS:%=build/%)
build/%: apps/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) $< $(LDFLAGS) -o $@
modules:
	$(MAKE) -C drivers/sh3001
	$(MAKE) -C drivers/spi-loop
host-test:
	python3 tests/host_test.py
clean:
	rm -f $(APPS:%=build/%)
.PHONY: all modules clean host-test
