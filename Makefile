CC      ?= gcc
CFLAGS  ?= -Os -Wall -Wextra
VERSION  = 0.2.0

all: vnimed test

vnimed: vnimed.c vnime.c vnime.h vnkeys.h
	$(CC) $(CFLAGS) -o $@ vnimed.c vnime.c
	strip $@

test: test.c vnime.c vnime.h
	$(CC) $(CFLAGS) -o $@ test.c vnime.c

check: vnimed test
	./test
	python3 test_vnimed.py

deb: vnimed
	rm -rf build/deb
	install -D -m 755 vnimed build/deb/usr/sbin/vnimed
	install -D -m 644 vnimed.service build/deb/lib/systemd/system/vnimed.service
	install -D -m 644 vnkeys.h build/deb/usr/include/vnkeys.h
	install -d build/deb/DEBIAN
	printf 'Package: vnimed\nVersion: $(VERSION)\nArchitecture: arm64\nMaintainer: vnimed\nDepends: libc6\nSection: utils\nPriority: optional\nDescription: System-wide Vietnamese input (Telex / VNI) for the M5 CardputerZero\n Grabs the built-in keyboard and re-creates it with uinput; zeroterm,\n zerobrowser and APPLaunch turn its key sequences back into text.\n Alt+Z on/off, Alt+K Telex/VNI.\n' > build/deb/DEBIAN/control
	printf '#!/bin/sh\nset -e\nsystemctl daemon-reload || true\nsystemctl enable vnimed.service || true\nsystemctl restart vnimed.service || true\n' > build/deb/DEBIAN/postinst
	printf '#!/bin/sh\nsystemctl disable --now vnimed.service || true\n' > build/deb/DEBIAN/prerm
	chmod 755 build/deb/DEBIAN/postinst build/deb/DEBIAN/prerm
	dpkg-deb -Zgzip --build --root-owner-group build/deb vnimed_$(VERSION)_arm64.deb

clean:
	rm -rf vnimed test build

.PHONY: all check deb clean
