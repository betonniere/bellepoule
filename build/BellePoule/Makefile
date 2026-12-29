VERSION_FILE  = ../../sources/BellePoule/application/version.h
VERSION_MAJOR = $(shell sed -n 's/^\#define VERSION  *"\(.*\)"/\1/p' $(VERSION_FILE))
VERSION_MINOR = $(shell sed -n 's/^\#define VERSION_REVISION  *"\(.*\)"/\1/p' $(VERSION_FILE))

PRODUCT       = bellepoule
FTP_FOLDER    = stable
WIN_INSTALLER = distributions/windows/Output/$(PRODUCT)-$(VERSION_MAJOR)-$(VERSION_MINOR)-win.exe

.SILENT:
.PHONY: help linux windows package-windows publish-windows poulerepeater-tag tests clean all

all: linux

help:
	@echo "make linux             Build Linux Debug (distributions/debug/linux)"
	@echo "make windows           Binaires Windows"
	@echo "make package-windows   Installeur windows (distributions/windows/Output)"
	@echo "make publish-windows   Build puis publication de l'installeur Windows"
	@echo "make poulerepeater-tag Propose une version de PouleRepeater, fixe __version__, committe et pose le tag poulerepeater-vX.Y.Z"
	@echo "make tests             Build et lance les tests du marshaller"
	@echo "make clean             Supprime les répertoires de build (debug, release)"

linux:
	cmake --preset linux
	cmake --build --preset linux

windows:
	cmake --preset windows-release
	cmake --build --preset windows-release

package-windows: windows
	cmake --build --preset windows-package

publish-windows: windows
	lftp -u betton.escrime ftp://ftpperso.free.fr -e "put -O /documents/BellePoule/$(FTP_FOLDER) $(WIN_INSTALLER); quit"

poulerepeater-tag:
	../../sources/PouleRepeater/tag.py

tests:
	cmake --preset linux
	cmake --build debug/linux --target bellepoule-marshaller-tests
	debug/linux/bellepoule-marshaller-tests

clean:
	rm -rf debug release
