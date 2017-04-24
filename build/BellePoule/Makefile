#----------------------------------------------------
#-- Variables ---------------------------------------
#----------------------------------------------------
ifeq (,$(wildcard ../../sources/BellePoule/application/version.h))
	VERSION_FILE = "sources/BellePoule/application/version.h"
else
	VERSION_FILE = "../../sources/BellePoule/application/version.h"
endif
VERSION_MAJOR:=$(shell grep "VERSION " $(VERSION_FILE) | sed 's/.* //')
VERSION_MINOR:=$(shell grep VERSION_REVISION $(VERSION_FILE) | sed 's/.* //')
VERSION_MATURITY:=$(shell grep VERSION_MATURITY $(VERSION_FILE) | sed 's/.* //')
ifneq ($(UBUNTU), windows)
	ifneq ($(VERSION_MATURITY), )
		STEP := "1"
	else
		STEP := $(shell echo $(VERSION_MATURITY) | sed 's/alpha0//' | sed 's/alpha//')
	endif
endif

PRODUCT      = bellepoule
OUTPUT       = Release
V            = 9
PACKAGE      = $(HOME)/Project/PPA/$(PRODUCT)
VERSION      = $(VERSION_MAJOR).$(VERSION_MINOR)
RELEASE      = $(PRODUCT)_$(VERSION)
LONG_VERSION = $(VERSION_MAJOR).$(VERSION_MINOR).$(V)
UBUNTU       = trusty
DATE         = $(shell date -R)
OSX_CROSS    = $(HOME)/Project/Osxcross/target/macports/pkgs/opt/local

GTK = gtk+-2.0
GOO = goocanvas

#----------------------------------------------------
#-- Compilers ---------------------------------------
#----------------------------------------------------
ifeq ($(UBUNTU), windows)
CC_FAMILY = i686-w64-mingw32-
EXE       = .exe
MINGW=$(HOME)/.local/share/crossroad/roads/w32/bellepoule
PKG_CONFIG = env PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR=$(MINGW)/lib/pkgconfig $(CC_FAMILY)pkg-config
else
CC_FAMILY  =
EXE        =
PKG_CONFIG = pkg-config
endif

WINDRES = $(CC_FAMILY)windres
CC      = $(CC_FAMILY)g++
AR      = $(CC_FAMILY)ar

ifeq ($(UBUNTU), osx)
PKG_CONFIG = x86_64-apple-darwin15-pkg-config
CC  = o64-clang++
#CC += -arch i386
CC += -arch x86_64
endif

ifeq ($(OUTPUT), Debug)
CC += -g
else
CC += -O2
endif

#----------------------------------------------------
#-- CFLAGS ------------------------------------------
#----------------------------------------------------
CFLAGS  =
CFLAGS += -pedantic
CFLAGS += -std=c++11
CFLAGS += -DGTK_DISABLE_SINGLE_INCLUDES
CFLAGS += -DGDK_PIXBUF_DISABLE_SINGLE_INCLUDES
CFLAGS += -DGSEAL_ENABLE
#CFLAGS += -DGDK_DISABLE_DEPRECATED
#CFLAGS += -DGTK_DISABLE_DEPRECATED
CFLAGS += -Wno-deprecated-declarations

CFLAGS += -Wall
CFLAGS += -Wcast-align
CFLAGS += -Wextra
CFLAGS += -Winit-self
CFLAGS += -Wmissing-include-dirs
CFLAGS += -Wredundant-decls
CFLAGS += -Wshadow
CFLAGS += -Wswitch-default
CFLAGS += -Wswitch-enum
CFLAGS += -Wundef
CFLAGS += -Wunreachable-code

CFLAGS += -Wno-int-to-pointer-cast
CFLAGS += -Wno-long-long
CFLAGS += -Wno-unused-parameter
CFLAGS += -Wno-variadic-macros
CFLAGS += -Wno-vla
ifeq ($(OUTPUT), Debug)
CFLAGS += -DDEBUG=1
endif

ifeq ($(UBUNTU), windows)
CFLAGS += -DWINDOWS_TEMPORARY_PATCH=1
CFLAGS += -DWIN32
else ifeq ($(UBUNTU), osx)
CFLAGS += -DOSX
CFLAGS += -Wno-cast-align
CFLAGS += -Wno-overloaded-virtual
CFLAGS += -Wno-unused-private-field
CFLAGS += -Wno-format-security
else
CFLAGS += -fPIC
endif

CFLAGS += $(shell $(PKG_CONFIG) --cflags $(GTK) glib-2.0 gthread-2.0 gmodule-2.0 libxml-2.0 $(GOO) libcurl libmicrohttpd libqrencode json-glib-1.0)

CFLAGS += -Isources/common
CFLAGS += -Isources/BellePoule

#----------------------------------------------------
#-- LDFLAGS -----------------------------------------
#----------------------------------------------------
LDFLAGS  = -lstdc++
LDFLAGS += -lssl
LDFLAGS += -lcrypto
LDFLAGS += -L$(OUTPUT)

ifeq ($(UBUNTU), windows)
LDFLAGS += -lws2_32
LDFLAGS += -liphlpapi
LDFLAGS += -lpthread
ifeq ($(OUTPUT), Release)
LDFLAGS += -mwindows
endif
endif
LDFLAGS += $(shell $(PKG_CONFIG) --libs $(GTK) glib-2.0 gthread-2.0 gmodule-2.0 libxml-2.0 $(GOO) libcurl libmicrohttpd libqrencode json-glib-1.0)

ifeq ($(UBUNTU), osx)
else ifeq ($(OUTPUT), Release)
LDFLAGS += -s
endif

#----------------------------------------------------
#-- Sources -----------------------------------------
#----------------------------------------------------
SRC  = $(wildcard sources/*/*/*.cpp)
SRC += $(wildcard sources/*/*/neo_swapper/*.cpp)
SRC += $(wildcard sources/*/*/dispatcher/*.cpp)
OBJ = $(SRC:.cpp=.o)
ifeq ($(UBUNTU), windows)
OBJ += sources/BellePoule/windows.o
endif

#----------------------------------------------------
#-- Targets -----------------------------------------
#----------------------------------------------------
all: output $(OUTPUT)/$(PRODUCT)$(EXE)

output:
	@mkdir -p $(OUTPUT)

#--

$(OUTPUT)/$(PRODUCT)$(EXE): $(OBJ)
	@echo "\033[1;31m" $@ "\033[0m"
	@$(CC) -o $@ $(OBJ) $(LDFLAGS)

#--

%.o: %.cpp
	@echo "\033[0;0m" $(notdir $@) "\033[0m"
	@$(CC) -o $@ -c $< $(CFLAGS)

%.o: %.rc
	@echo "\033[1;33m" $@ "\033[0m"
	@$(WINDRES) --output=$@ --input=$<

#--
vars:
	@echo "\033[1;41m**** Variables ****\033[0m"
	@echo "$(VERSION)"
	@echo "$(VERSION_MATURITY)"
	@echo "$(STEP)"
	@echo "---------------"
	@echo $(CFLAGS)
	@echo "---------------"
	@echo $(LDFLAGS)
	@echo ""

valgrind:
	G_SLICE=always-malloc G_DEBUG=gc-friendly valgrind --log-file=memory_leak.log --tool=memcheck --leak-check=full --leak-resolution=high --num-callers=20 $(OUTPUT)/$(PRODUCT)
	#G_SLICE=always-malloc G_DEBUG=gc-friendly valkyrie $(OUTPUT)/$(PRODUCT)

#----------------------------------------------------
#-- Packaging ---------------------------------------
#----------------------------------------------------
ifeq ($(UBUNTU), windows)
prepare_resources = prepare_windows_resources
build_staging     = build_windows
publish_staging   = publish_windows
RESOURCES         = $(PACKAGE)/$(RELEASE)/resources
else ifeq ($(UBUNTU), archlinux)
prepare_arch      = prepare_arch
build_staging     = build_arch
publish_staging   = publish_arch
else ifeq ($(UBUNTU), osx)
prepare_osx       = prepare_osx
prepare_examples  = prepare_examples
prepare_resources = prepare_resources
build_staging     = build_osx
publish_staging   = publish_osx
EXAMPLES          = $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/$(PRODUCT)/Exemples
RESOURCES         = $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/$(PRODUCT)/resources
else
prepare_ubuntu    = prepare_ubuntu
prepare_www       = prepare_www
prepare_examples  = prepare_examples
prepare_resources = prepare_resources
build_staging     = build_ubuntu
publish_staging   = publish_ubuntu
EXAMPLES          = $(PACKAGE)/$(RELEASE)/Exemples
RESOURCES         = $(PACKAGE)/$(RELEASE)/resources
endif

package: prepare_staging $(prepare_arch) $(prepare_ubuntu) $(prepare_osx) prepare_sources $(prepare_examples) $(prepare_resources) $(prepare_www)
	rm -rf `find $(PACKAGE) -name "*~*"`
	rm -rf `find $(PACKAGE) -name "*.swp"`
	rm -rf `find $(PACKAGE) -name ".*.swp"`
	find $(PACKAGE)/$(RELEASE) -type f -exec chmod a-x {} \;

prepare_osx:
	cp -rf osx/$(PRODUCT).app $(PACKAGE)/$(RELEASE)
	sed -i 's/__VERSION__/$(subst $\",,$(LONG_VERSION))/' $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Info.plist
	cp $(OSX_CROSS)/../relocated/*.dylib $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Frameworks
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/fr/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/fr/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/fr/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/fr/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/fr/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/fr/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/fr/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/nl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/nl/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/nl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/nl/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/nl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/nl/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/nl/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pl/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pl/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pl/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pl/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ca/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ca/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ca/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ca/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ca/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ca/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ca/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/de/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/de/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/de/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/de/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/de/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/de/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/de/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ru/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ru/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ru/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ru/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ru/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ru/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ru/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ar/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ar/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ar/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ar/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ar/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ar/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ar/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/es/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/es/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/es/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/es/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/es/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/es/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/es/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/it/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/it/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/it/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/it/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/it/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/it/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/it/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ko/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ko/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ko/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ko/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ko/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ko/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ko/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pt/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pt/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pt/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pt/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pt/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/pt/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/pt/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sv/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sv/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sv/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sv/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sv/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sv/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sv/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ja/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ja/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ja/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ja/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ja/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/ja/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/ja/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/hu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/hu/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/hu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/hu/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/hu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/hu/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/hu/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sl/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sl/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sl/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/sl/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/sl/LC_MESSAGES
	mkdir -p $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/eu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/eu/LC_MESSAGES/glib20.mo           $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/eu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/eu/LC_MESSAGES/gtk20.mo            $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/eu/LC_MESSAGES
	cp $(OSX_CROSS)/share/locale/eu/LC_MESSAGES/gtk20-properties.mo $(PACKAGE)/$(RELEASE)/$(PRODUCT).app/Contents/Resources/share/locale/eu/LC_MESSAGES

prepare_arch:
	git clone --quiet git+ssh://aur@aur.archlinux.org/$(PRODUCT).git $(PACKAGE)/$(RELEASE)/arch
	cp -rf arch/* $(PACKAGE)/$(RELEASE)/arch

prepare_ubuntu: prepare_debian prepare_changelog prepare_control prepare_rules prepare_copyright prepare_desktop

prepare_examples:
	mkdir -p $(EXAMPLES)
	cp -f  ../../Exemples/exemple.cotcot      $(EXAMPLES)
	mkdir -p $(EXAMPLES)/FFE
	cp -rf ../../Exemples/FFE/Individuelle.XML $(EXAMPLES)/FFE
	cp -rf ../../Exemples/FFE/ParEquipe.XML    $(EXAMPLES)/FFE
	cp -rf ../../Exemples/FFE/Fencers.FFF      $(EXAMPLES)/FFE
	cp -rf ../../Exemples/FFE/Referees.txt     $(EXAMPLES)/FFE
	mkdir -p $(EXAMPLES)/Classements
	cp -rf ../../Exemples/Classements/EHBEN.TXT $(EXAMPLES)/Classements
	cp -rf ../../Exemples/Classements/EHBEN.xml $(EXAMPLES)/Classements
	cp -rf ../../Exemples/Classements/FHBEN.xml $(EXAMPLES)/Classements
	cp -rf ../../Exemples/Classements/FHBEN.xml $(EXAMPLES)/Classements
	find $(EXAMPLES) -type f -exec chmod a-x {} \;

prepare_www:
	mkdir $(PACKAGE)/$(RELEASE)/www
	cp -rf ../../sources/www/*\.* $(PACKAGE)/$(RELEASE)/www
	rm -rf $(PACKAGE)/$(RELEASE)/www/cotcot
	cp -f  99-bellepoule.conf $(PACKAGE)/$(RELEASE)/99-$(PRODUCT).conf
	sed -i 's/bellepoule/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/99-$(PRODUCT).conf
	mkdir -p $(PACKAGE)/$(RELEASE)/scripts
	cp -f  ../../scripts/www*sh $(PACKAGE)/$(RELEASE)/scripts
	sed -i 's/bellepouledebug/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/scripts/wwwstart.sh
	sed -i 's/bellepouledebug/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/scripts/wwwstop.sh

prepare_windows_resources:
	mkdir -p $(RESOURCES)
	cp -f ../../resources/exe.ico $(RESOURCES)
	ln -s $(MINGW)/bin/*dll $(PACKAGE)/$(RELEASE)

prepare_resources:
	mkdir -p $(RESOURCES)/translations
	cp -f ../../resources/translations/user_manual.pdf $(RESOURCES)/translations
	cp -f ../../resources/translations/index.txt $(RESOURCES)/translations
	cp -rf ../../resources/translations/fr    $(RESOURCES)/translations
	cp -rf ../../resources/translations/de    $(RESOURCES)/translations
	cp -rf ../../resources/translations/nl    $(RESOURCES)/translations
	cp -rf ../../resources/translations/pl    $(RESOURCES)/translations
	cp -rf ../../resources/translations/ru    $(RESOURCES)/translations
	cp -rf ../../resources/translations/ar    $(RESOURCES)/translations
	cp -rf ../../resources/translations/es    $(RESOURCES)/translations
	cp -rf ../../resources/translations/ca    $(RESOURCES)/translations
	cp -rf ../../resources/translations/it    $(RESOURCES)/translations
	cp -rf ../../resources/translations/ko    $(RESOURCES)/translations
	cp -rf ../../resources/translations/pt    $(RESOURCES)/translations
	cp -rf ../../resources/translations/pt_BR $(RESOURCES)/translations
	cp -rf ../../resources/translations/sv    $(RESOURCES)/translations
	cp -rf ../../resources/translations/ja    $(RESOURCES)/translations
	cp -rf ../../resources/translations/hu    $(RESOURCES)/translations
	cp -rf ../../resources/translations/sl    $(RESOURCES)/translations
	cp -rf ../../resources/translations/eu    $(RESOURCES)/translations
	mkdir -p $(RESOURCES)/glade
	cp -f ../../resources/glade/*.png   $(RESOURCES)/glade
	cp -f ../../resources/glade/*.jpg   $(RESOURCES)/glade
	cp -f ../../resources/glade/*.glade $(RESOURCES)/glade
	cp -rf ../../resources/countries      $(RESOURCES)/countries
	cp -rf ../../resources/localized_data $(RESOURCES)/localized_data
	find $(RESOURCES) -type f -exec chmod a-x {} \;

prepare_sources: clean_sources
	mkdir -p $(PACKAGE)/$(RELEASE)/sources
	cp -rf ../../sources/BellePoule $(PACKAGE)/$(RELEASE)/sources/BellePoule
	cp -rf ../../sources/common     $(PACKAGE)/$(RELEASE)/sources/common

prepare_staging:
	rm -rf $(PACKAGE)/*
	mkdir -p $(PACKAGE)/$(RELEASE)
	cp Makefile $(PACKAGE)/$(RELEASE)

prepare_debian:
	cp -rf debian $(PACKAGE)/$(RELEASE)

prepare_changelog:
	rm -f $(PACKAGE)/$(RELEASE)/debian/changelog
	@echo "$(PRODUCT) ($(VERSION)ubuntu$(STEP)~$(UBUNTU)$(V)) $(UBUNTU); urgency=low" > $(PACKAGE)/$(RELEASE)/debian/changelog
	@echo "" >> $(PACKAGE)/$(RELEASE)/debian/changelog
	@echo "  * Miscellaneous improvements" >> $(PACKAGE)/$(RELEASE)/debian/changelog
	@echo "" >> $(PACKAGE)/$(RELEASE)/debian/changelog
	@echo " -- betonniere <bellepoule.dev@free.fr>  $(DATE)" >> $(PACKAGE)/$(RELEASE)/debian/changelog

prepare_control:
	# language-pack-gnome-fr-base  ...
	sed -i 's/__PRODUCT__/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/debian/control
ifeq ($(PRODUCT), bellepoulebeta)
	sed -i 's/Replaces/#Replaces/' $(PACKAGE)/$(RELEASE)/debian/control
endif

prepare_rules:
	sed -i 's/__PRODUCT__/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/debian/rules

prepare_copyright:
	sed -i 's/__PRODUCT__/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/debian/copyright

prepare_desktop:
	cp -f $(PACKAGE)/$(RELEASE)/debian/*.desktop.template $(PACKAGE)/$(RELEASE)/debian/$(PRODUCT).desktop
	sed -i 's/__PRODUCT__/$(PRODUCT)/g' $(PACKAGE)/$(RELEASE)/debian/$(PRODUCT).desktop
	rm -f $(PACKAGE)/$(RELEASE)/debian/*.desktop.template

build:   $(build_staging)
publish: $(publish_staging)

build_windows: all
	cp Release/$(PRODUCT)*.exe ~/Project/Gtk/$(VERSION_MAJOR).0/build/BellePoule/windows/exe/
	#echo "cp Debug/$(PRODUCT)-*.exe ~/Project/Gtk/$(VERSION)/build/BellePoule/windows/exe/"
	#cp ~/Project/Gtk/$(VERSION)/build/BellePoule/windows/exe/$(PRODUCT)-*.exe ~/.wine/drive_c/Program\ Files\ \(x86\)/$(PRODUCT)/bin
	env WINEPREFIX="$(HOME)/.wine" wine C:\\windows\\command\\start.exe /Unix $(HOME)/.wine/dosdevices/c:/users/Public/Start\ Menu/Programs/Inno\ Setup\ 5/Inno\ Setup\ Compiler.lnk

publish_windows:
	lftp ftp://betton.escrime:`ssh-askpass`@ftpperso.free.fr -e "put -O /documents/BellePoule ~/Project/Gtk/$(VERSION)/build/BellePoule/windows/Output/setup$(VERSION_MAJOR)_$(VERSION_MINOR)$(VERSION_MATURITY).exe; quit"

build_osx: all
	cp Release/$(PRODUCT) $(PRODUCT).app/Contents/MacOS/$(PRODUCT)-bin
	chmod a+x $(PRODUCT).app/Contents/MacOS/$(PRODUCT)
	find $(PRODUCT).app/Contents/Frameworks -type f -printf "%f\n" | while read lib;\
		do \
		install_name_tool -change /opt/local/lib/$$lib @executable_path/../Frameworks/$$lib $(PRODUCT).app/Contents/MacOS/$(PRODUCT)-bin; \
		done
	zip -qr $(PRODUCT)_$(subst .,_,$(LONG_VERSION)).zip $(PRODUCT).app

publish_osx:
	lftp ftp://betton.escrime:`ssh-askpass`@ftpperso.free.fr -e "put -O /documents/BellePoule $(PRODUCT)_$(subst .,_,$(LONG_VERSION)).zip; quit"

build_ubuntu:
	debuild -us -uc --lintian-opts --color always

publish_ubuntu:
	debuild -S -sa -k`gpg -K | grep "sec " | sed 's/.*\///' | sed 's/ .*//'`
	dput ppa:betonniere/bellepoule ../$(PRODUCT)*_source.changes

build_arch:
	python arch/make_archlinux.py
	git -C arch add .
	git -C arch commit --quiet -m "$(VERSION)-$(STEP)"

publish_arch:
	git -C arch push origin master

#----------------------------------------------------
#-- debuild -----------------------------------------
#----------------------------------------------------
.PHONY: install clean_sources

install:
	mkdir -p $(DESTDIR)/usr/bin
	mkdir -p $(DESTDIR)/usr/lib/$(PRODUCT)
	install $(OUTPUT)/$(PRODUCT) $(DESTDIR)/usr/bin/$(PRODUCT)
	mkdir -p $(DESTDIR)/usr/share/applications
	install --mode=644 debian/$(PRODUCT).desktop $(DESTDIR)/usr/share/applications/$(PRODUCT).desktop
	mkdir -p $(DESTDIR)/usr/share/$(PRODUCT)
	#Examples
	mkdir -p `find Exemples -type d | sed 's?Exemples?$(DESTDIR)/usr/share/$(PRODUCT)/&?'`
	find Exemples -type f  | while read file;\
		do \
		install --mode=644 $$file '$(DESTDIR)/usr/share/$(PRODUCT)/'$$file ;\
		done
	#Resources
	mkdir -p `find resources -type d | sed 's?resources?$(DESTDIR)/usr/share/$(PRODUCT)/&?'`
	find resources -type f  | while read file;\
		do \
		install --mode=644 $$file '$(DESTDIR)/usr/share/$(PRODUCT)/'$$file ;\
		done
	#Lighttpd
	mkdir -p $(DESTDIR)/etc/lighttpd/conf-available
	install --mode=644 99-$(PRODUCT).conf '$(DESTDIR)/etc/lighttpd/conf-available/'99-$(PRODUCT).conf ;
	mkdir -p `find www -type d | sed 's?www?$(DESTDIR)/usr/share/$(PRODUCT)/webserver/LightTPD/&?'`
	find www -type f  | while read file;\
		do \
		install --mode=644 $$file '$(DESTDIR)/usr/share/$(PRODUCT)/webserver/LightTPD/'$$file ;\
		done
	mkdir -p `find scripts -type d | sed 's?scripts?$(DESTDIR)/usr/share/$(PRODUCT)/&?'`
	find scripts -type f  | while read file;\
		do \
		install --mode=755 $$file '$(DESTDIR)/usr/share/$(PRODUCT)/'$$file ;\
		done
	install --mode=1777 -d $(DESTDIR)/usr/share/$(PRODUCT)/webserver/LightTPD/www/cotcot

clean_sources:
	rm -f `find ../../sources -name "*.o"`
	rm -rf $(OUTPUT)

#----------------------------------------------------
#-- Help --------------------------------------------
#----------------------------------------------------
help: vars
	@echo "\033[1;43m**** Archlinux ****\033[0m"
	@echo "make -s UBUNTU=archlinux V=$(V) package"
	@echo ""
	@echo "cd $(PACKAGE)/$(RELEASE)"
	@echo "make -s UBUNTU=archlinux build"
	@echo "make -s UBUNTU=archlinux publish"
	@echo ""
	@echo "\033[1;42m**** Windows ****\033[0m"
	@echo "make -s UBUNTU=windows V=$(V) package"
	@echo ""
	@echo "cd $(PACKAGE)/$(RELEASE)"
	@echo "make -s UBUNTU=windows build"
	@echo "make -s UBUNTU=windows publish"
	@echo ""
	@echo "\033[1;45m**** MacOs ****\033[0m"
	@echo "make -s UBUNTU=osx V=$(V) package"
	@echo ""
	@echo "cd $(PACKAGE)/$(RELEASE)"
	@echo "make -s UBUNTU=osx V=$(V) build"
	@echo "make -s UBUNTU=osx V=$(V) publish"
	@echo ""
	@echo "\033[1;44m**** Ubuntu ****\033[0m"
	@echo "make -s UBUNTU=precise V=$(V) package"
	@echo "make -s UBUNTU=trusty  V=$(V) package"
	@echo "make -s UBUNTU=vivid   V=$(V) package"
	@echo "make -s UBUNTU=xenial  V=$(V) package"
	@echo ""
	@echo "cd $(PACKAGE)/$(RELEASE)"
	@echo "make build"
	@echo "make publish"
	@#echo "ftp /~betonniere/bellepoule/ubuntu packagename_version.tar.gz, packagename_version_source.changes, packagename_version.dsc"
