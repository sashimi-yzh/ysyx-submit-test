TESTS := $(patsubst $(CURDIR)/tests/%.S,%,$(wildcard $(CURDIR)/tests/*.S))

ifeq ($(TEST),)
.DEFAULT_GOAL := all
.PHONY: all run clean $(TESTS)

all: $(TESTS)

$(TESTS):
	+@$(MAKE) --no-print-directory TEST=$@ image

run:
	+@status=0; for test in $(TESTS); do \
	  if $(MAKE) --no-print-directory TEST=$$test run; then \
	    printf '[%s] PASS\n' "$$test"; \
	  else \
	    printf '[%s] FAIL\n' "$$test"; \
	    status=1; \
	  fi; \
	done; exit $$status

clean:
	rm -rf $(CURDIR)/build/
else
ifneq ($(TEST),$(firstword $(filter $(TESTS),$(TEST))))
$(error Unknown TEST=$(TEST). Available tests: $(TESTS))
endif
ifneq ($(filter native,$(ARCH) $(PLATFORM)),)
$(error mytest requires a RISC-V target)
endif

NAME := $(TEST)
SRCS := tests/$(TEST).S
LOG_DIR ?= $(CURDIR)/build/$(ISA)-$(PLATFORM)/log/$(TEST)
ifeq ($(strip $(ARCH)),)
DUT ?= npc
endif

include $(AM_HOME)/Makefile
endif
