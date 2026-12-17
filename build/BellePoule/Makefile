# Raccourcis pour la chaîne CMake (voir CMakeLists.txt et CMakePresets.json)

VERSION_FILE  = ../../sources/BellePoule/application/version.h
VERSION_MAJOR = $(shell sed -n 's/^\#define VERSION  *"\(.*\)"/\1/p' $(VERSION_FILE))
VERSION_MINOR = $(shell sed -n 's/^\#define VERSION_REVISION  *"\(.*\)"/\1/p' $(VERSION_FILE))

PRODUCT       = bellepoule
FTP_FOLDER    = stable
WIN_INSTALLER = distributions/windows/Output/$(PRODUCT)-$(VERSION_MAJOR)-$(VERSION_MINOR)-win.exe

.PHONY: help linux windows publish_windows clean all

all: linux

help:
	@echo "make debug            Build Linux Debug (debug/linux)"
	@echo "make clean            Supprime les répertoires de build (debug, release)"
	@echo "make windows          Installeur Windows (distributions/windows/Output)"
	@echo "make publish_windows  Build puis publication de l'installeur Windows"

linux:
	cmake --preset linux
	cmake --build --preset linux

windows:
	cmake --preset windows-release
	cmake --build --preset windows-release

windows-package: windows
	cmake --build --preset windows-package

clean:
	rm -rf debug release

publish_windows: windows
	lftp -u betton.escrime ftp://ftpperso.free.fr -e "put -O /documents/BellePoule/$(FTP_FOLDER) $(WIN_INSTALLER); quit"
