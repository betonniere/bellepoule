.SILENT:

MSYS2_SYSROOT = $(HOME)/Perso/Gtk/5.0/build/BellePoule/windows/msys2/root
TARGET = x86_64-w64-mingw32

GLIB_GENMARSHAL = glib-genmarshal
GLIB_MKENUMS = glib-mkenums

ENV_MINGW = \
    PKG_CONFIG_SYSROOT_DIR=$(MSYS2_SYSROOT) \
    PKG_CONFIG_LIBDIR=$(MSYS2_SYSROOT)/mingw64/lib/pkgconfig:$(MSYS2_SYSROOT)/mingw64/share/pkgconfig \
    PKG_CONFIG_PATH="" \
    CC=$(TARGET)-gcc \
    CXX=$(TARGET)-g++ \
    AR=$(TARGET)-ar \
    RANLIB=$(TARGET)-ranlib \
    STRIP=$(TARGET)-strip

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
	    --prefix=/mingw64 \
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
