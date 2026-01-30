.SILENT:

PACKAGES = gtk2 curl libmicrohttpd qrencode json-glib libzip libusb gtk-engine-murrine

clean:
	git clean -fdx

browse:
	./winpkg.py browse

init:
	./winpkg.py init

install:
	./winpkg.py install $(PACKAGES)
