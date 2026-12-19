.SILENT:

# Selected environment, stored by "make mingw64" / "make ucrt64" (default: mingw64)
-include .winpkg-env
WINPKG_ENV ?= mingw64
WINPKG = ./winpkg.py --env $(WINPKG_ENV)

PACKAGES = gtk2 curl libmicrohttpd libwebsockets qrencode json-glib libzip libusb gtk-engine-murrine

.PHONY: mingw64 ucrt64 clang64 env

mingw64 ucrt64 clang64:
	echo "WINPKG_ENV := $@" > .winpkg-env
	echo "Environment: $@ (run \"make install\" to populate root/)"

env:
	echo "Environment: $(WINPKG_ENV)"

browse:
	$(WINPKG) browse

init:
	$(WINPKG) init

lock:
	$(WINPKG) lock $(PACKAGES)

install:
	$(WINPKG) install
