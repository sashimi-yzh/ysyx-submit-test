KLIB := ../../abstract-machine/klib
SRCS := main.c $(addprefix $(KLIB)/src/,string.c stdlib.c stdio.c)
BIN := build/klib-test

.PHONY: run clean
run: $(BIN)
	@timeout 5s ./$(BIN) || { rc=$$?; \
	  if [ $$rc -eq 124 ]; then echo '[TIMEOUT] Check the last [TEST] above'; fi; \
	  exit $$rc; }

$(BIN): $(SRCS) am.h $(wildcard $(KLIB)/include/*.h) Makefile
	@mkdir -p build
	@clang -m32 -ffreestanding -fno-builtin -fno-stack-protector -nostdlib \
	  -ffunction-sections -Wl,--gc-sections -static -fno-pie -mstackrealign -g -Wall -I. -I$(KLIB)/include $(SRCS) -o $@

clean:
	@rm -f $(BIN)
