BUILD_DIR := $(CURDIR)/build
CONF := $(BUILD_DIR)/conf
SOURCES := $(addprefix $(CURDIR)/,conf.c confdata.c expr.c preprocess.c symbol.c util.c) \
	$(BUILD_DIR)/lexer.lex.c $(BUILD_DIR)/parser.tab.c

$(CONF): $(SOURCES) $(wildcard $(CURDIR)/*.h) $(CURDIR)/menu.c $(CURDIR)/Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) -O2 -I$(CURDIR) -DYYDEBUG $(SOURCES) -o $@ $(LDFLAGS)

$(BUILD_DIR)/parser.tab.c $(BUILD_DIR)/parser.tab.h &: $(CURDIR)/parser.y
	@mkdir -p $(@D)
	bison -d -o $(BUILD_DIR)/parser.tab.c $<

$(BUILD_DIR)/lexer.lex.c: $(CURDIR)/lexer.l $(BUILD_DIR)/parser.tab.h
	flex -o $@ $<
