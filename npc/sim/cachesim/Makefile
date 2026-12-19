CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic
TARGET := cachesim

.PHONY: all clean dse

all: $(TARGET)

$(TARGET): cachesim.c
	$(CC) $(CFLAGS) -o $@ $<

dse: $(TARGET)
	python3 run_dse.py

clean:
	rm -f $(TARGET)
