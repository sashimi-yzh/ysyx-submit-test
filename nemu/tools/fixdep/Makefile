BUILD_DIR := $(CURDIR)/build

$(BUILD_DIR)/fixdep: $(CURDIR)/fixdep.c $(CURDIR)/Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -O2 $< -o $@ $(LDFLAGS)
