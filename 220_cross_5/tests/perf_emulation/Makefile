# Host and aarch64 builds of the deterministic CPU benchmark.
CFLAGS ?= -O2 -std=c11 -ffp-contract=off -fno-fast-math -Wall -Wextra
CROSS  ?= aarch64-linux-gnu-

.PHONY: all clean check
all: bench_cpu bench_cpu_arm64

bench_cpu: bench_cpu.c
	$(CC) $(CFLAGS) -o $@ $<

bench_cpu_arm64: bench_cpu.c
	$(CROSS)gcc $(CFLAGS) -static -o $@ $<

check: bench_cpu
	./validate.sh

clean:
	rm -f bench_cpu bench_cpu_arm64
