ifeq ($(origin CC),default)
  CC := $(shell for c in cc gcc clang; do command -v $$c 2>/dev/null && break; done)
  ifeq ($(CC),)
    CC := cc
  endif
endif

CFLAGS   ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS ?=
LDFLAGS  ?=
LDLIBS   ?= -lm

PREFIX   ?= /usr/local
BINDIR    = $(PREFIX)/bin

CACHE_DIR = .cache
BIN       = $(CACHE_DIR)/om
TESTS     = $(CACHE_DIR)/test-morph $(CACHE_DIR)/test-gather $(CACHE_DIR)/test-colors $(CACHE_DIR)/test-metrics $(CACHE_DIR)/test-render

.PHONY: all run install uninstall test test-c clean

all: $(BIN)

$(BIN): src/om.c src/mantra.h src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) src/om.c $(LDFLAGS) $(LDLIBS) -o $@
	@if c=$$(command -v "$(firstword $(CC))" 2>/dev/null); then printf '%s\n' "$$c" > "$(CACHE_DIR)/compiler"; fi

run: $(BIN)
	./$(BIN)

install: $(BIN)
	mkdir -p "$(DESTDIR)$(BINDIR)"
	install -m 755 "$(BIN)" "$(DESTDIR)$(BINDIR)/om"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/om"

$(CACHE_DIR)/test-morph: tests/test_morph.c src/om.c src/mantra.h src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_morph.c $(LDFLAGS) $(LDLIBS) -o $@

$(CACHE_DIR)/test-gather: tests/test_gather.c src/om.c src/mantra.h src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_gather.c $(LDFLAGS) $(LDLIBS) -o $@

$(CACHE_DIR)/test-colors: tests/test_colors.c src/om.c src/mantra.h src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_colors.c $(LDFLAGS) $(LDLIBS) -o $@

$(CACHE_DIR)/test-metrics: tests/test_metrics.c src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_metrics.c $(LDFLAGS) $(LDLIBS) -o $@

$(CACHE_DIR)/test-render: tests/test_render.c src/om.c src/mantra.h src/metrics.h
	@mkdir -p "$(CACHE_DIR)"
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_render.c $(LDFLAGS) $(LDLIBS) -o $@

test-c: $(TESTS)
	./$(CACHE_DIR)/test-morph
	./$(CACHE_DIR)/test-gather
	./$(CACHE_DIR)/test-colors
	./$(CACHE_DIR)/test-metrics
	./$(CACHE_DIR)/test-render

test: $(BIN) test-c
	python3 tests/test_terminal.py

clean:
	rm -rf "$(CACHE_DIR)"
