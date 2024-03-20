.SILENT:

PACKAGES = gtk2 curl libmicrohttpd qrencode json-glib libzip libusb

clean:
	git clean -fdx

browse:
	./winpkg.py browse

init:
	./winpkg.py init

install:
	./winpkg.py install $(PACKAGES)
