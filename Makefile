CC ?= gcc
CFLAGS = -Wall -Wextra -std=gnu11 -Iinclude
LDFLAGS = -pthread

SRC_DIR = src
BUILD_DIR = build
BIN = $(BUILD_DIR)/c_server

SRCS = $(wildcard $(SRC_DIR)/*.c)
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

# FHS install locations. Override e.g. `make install PREFIX=/usr` or stage
# with `make install DESTDIR=/tmp/stage` without touching the real filesystem.
PREFIX ?= /usr/local
SYSCONFDIR ?= /etc
SHAREDIR ?= $(PREFIX)/share
SRVDIR ?= /srv
LOGDIR ?= /var/log

.PHONY: all clean install uninstall test run

all: $(BIN)

$(BIN): $(OBJS) | $(BUILD_DIR)
	$(CC) $(OBJS) -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)

# Binary -> $(PREFIX)/bin              (locally built, not distro-packaged)
# Config -> $(SYSCONFDIR)/c_server     (host-specific config)
# Content -> $(SRVDIR)/c_server/www    (FHS /srv: data served by this system)
# Errors -> $(SHAREDIR)/c_server/errors (app-shipped, architecture-independent data)
# Logs -> $(LOGDIR)/c_server           (FHS /var/log)
install: all
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 $(BIN) $(DESTDIR)$(PREFIX)/bin/c_server
	install -d $(DESTDIR)$(SYSCONFDIR)/c_server
	if [ ! -f $(DESTDIR)$(SYSCONFDIR)/c_server/c_server.conf ]; then \
		install -m 644 etc/c_server.conf.example $(DESTDIR)$(SYSCONFDIR)/c_server/c_server.conf; \
	fi
	install -d $(DESTDIR)$(SHAREDIR)/c_server/errors
	cp -r share/errors/. $(DESTDIR)$(SHAREDIR)/c_server/errors/
	install -d $(DESTDIR)$(SRVDIR)/c_server/www
	cp -r srv/www/. $(DESTDIR)$(SRVDIR)/c_server/www/
	install -d $(DESTDIR)$(LOGDIR)/c_server

# Leaves $(SYSCONFDIR)/c_server and $(LOGDIR)/c_server in place: config and
# logs are host state, not application files, so uninstall shouldn't delete them.
uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/c_server
	rm -rf $(DESTDIR)$(SHAREDIR)/c_server
	rm -rf $(DESTDIR)$(SRVDIR)/c_server
	@echo "Note: $(DESTDIR)$(SYSCONFDIR)/c_server and $(DESTDIR)$(LOGDIR)/c_server were left in place"

test: all
	./tests/smoke_test.sh

# Runs from the repo root using the dev ./c_server.conf (relative paths into
# ./srv/www and ./share/errors), so no install step is needed to try it out.
run: all
	./$(BIN)
