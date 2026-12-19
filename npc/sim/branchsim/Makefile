CC ?= cc
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Wpedantic
TARGET := branchsim

.PHONY: all clean

all: $(TARGET)

$(TARGET): branchsim.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET)
