.SILENT:

WINPKG_DIR = $(HOME)/Perso/Gtk/5.0/build/BellePoule/distributions/windows/msys2
-include $(WINPKG_DIR)/.winpkg-env
WINPKG_ENV ?= mingw64
MSYS2_SYSROOT = $(WINPKG_DIR)/root
LLVM_MINGW ?= $(HOME)/Perso/llvm-mingw-20261202-ucrt-ubuntu-22.04-x86_64
TARGET = x86_64-w64-mingw32

GLIB_GENMARSHAL = glib-genmarshal
GLIB_MKENUMS = glib-mkenums

ifeq ($(WINPKG_ENV), mingw64)
TOOLS = $(TARGET)
else
TOOLS = $(LLVM_MINGW)/bin/$(TARGET)
endif

ENV_MINGW = \
    PKG_CONFIG_SYSROOT_DIR=$(MSYS2_SYSROOT) \
    PKG_CONFIG_LIBDIR=$(MSYS2_SYSROOT)/$(WINPKG_ENV)/lib/pkgconfig:$(MSYS2_SYSROOT)/$(WINPKG_ENV)/share/pkgconfig \
    PKG_CONFIG_PATH="" \
    CC=$(TOOLS)-gcc \
    CFLAGS="-O2 -Wno-incompatible-pointer-types -Wno-deprecated-declarations" \
    CXX=$(TOOLS)-g++ \
    AR=$(TOOLS)-ar \
    RANLIB=$(TOOLS)-ranlib \
    STRIP=$(TOOLS)-strip

GOOCANVAS_DIR = $(CURDIR)/goocanvas
SRC_DIR = $(GOOCANVAS_DIR)/src

clean:
	git -C $(GOOCANVAS_DIR) clean -fdx

#
# Linux build
#
#
autogen-linux:
	cd $(GOOCANVAS_DIR) && ./autogen.sh

linux: clean autogen-linux
	cd $(GOOCANVAS_DIR) && ./configure
	cd $(GOOCANVAS_DIR) && make
	cd $(GOOCANVAS_DIR) && sudo make install

#
# Windows build
#
#
autogen-windows:
	cd $(GOOCANVAS_DIR) && NOCONFIGURE=1 ./autogen.sh

configure-windows:
	cd $(GOOCANVAS_DIR) && $(ENV_MINGW) ./configure \
	    --host=$(TARGET) \
	    --prefix=/$(WINPKG_ENV) \
	    --disable-docs \
	    --disable-introspection \
	    GLIB_GENMARSHAL=$(GLIB_GENMARSHAL) \
	    GLIB_MKENUMS=$(GLIB_MKENUMS)
	
	# On force la création des headers générés en utilisant les règles du Makefile interne
	# mais avec les outils de l'hôte.
	cd $(SRC_DIR) && $(MAKE) goocanvasmarshal.h goocanvasmarshal.c goocanvasenumtypes.h goocanvasenumtypes.c \
		GLIB_GENMARSHAL=$(GLIB_GENMARSHAL) \
		GLIB_MKENUMS=$(GLIB_MKENUMS)

windows: clean autogen-windows configure-windows
	cd $(GOOCANVAS_DIR) && $(ENV_MINGW) make
	git -C $(GOOCANVAS_DIR) checkout .
	
	cd $(GOOCANVAS_DIR) && make DESTDIR=$(MSYS2_SYSROOT) install
