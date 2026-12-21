# Raccourcis pour la chaîne CMake (voir CMakeLists.txt et CMakePresets.json)

VERSION_FILE  = ../../sources/BellePoule/application/version.h
VERSION_MAJOR = $(shell sed -n 's/^\#define VERSION  *"\(.*\)"/\1/p' $(VERSION_FILE))
VERSION_MINOR = $(shell sed -n 's/^\#define VERSION_REVISION  *"\(.*\)"/\1/p' $(VERSION_FILE))

PRODUCT       = bellepoule
FTP_FOLDER    = stable
WIN_INSTALLER = distributions/windows/Output/$(PRODUCT)-$(VERSION_MAJOR)-$(VERSION_MINOR)-win.exe

.SILENT:
.PHONY: help linux windows package-windows publish-windows livepoule-tag clean all

all: linux

help:
	@echo "make linux            Build Linux Debug (distributions/debug/linux)"
	@echo "make windows          Binaires Windows"
	@echo "make package-windows  Installeur windows (distributions/windows/Output)"
	@echo "make publish-windows  Build puis publication de l'installeur Windows"
	@echo "make livepoule-tag    Propose une version de LivePoule, fixe __version__, committe et pose le tag livepoule-vX.Y.Z"
	@echo "make clean            Supprime les répertoires de build (debug, release)"

linux:
	cmake --preset linux
	cmake --build --preset linux

windows:
	cmake --preset windows-release
	cmake --build --preset windows-release

windows-package: windows
	cmake --build --preset windows-package

publish-windows: windows
	lftp -u betton.escrime ftp://ftpperso.free.fr -e "put -O /documents/BellePoule/$(FTP_FOLDER) $(WIN_INSTALLER); quit"

livepoule-tag:
	../../sources/LivePoule/tag.py

clean:
	rm -rf debug release
