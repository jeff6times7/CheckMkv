VERSION := 2.3.2
TAGLIB := taglib-$(VERSION)
ARCHIVE := local/$(TAGLIB).tar.gz
SHA256 := 3ca2d8afaa7f1cf7f6ed10e511ebc368bfacd6dcaa3dbfa690b89e502e8963dc
LIB := local/lib/libtag.a
BINDIR := $(HOME)/bin
JOBS := 4

.PHONY: all build install clean

all: install

build: checkmkv

$(ARCHIVE):
	mkdir -p local
	curl -fL --retry 3 -o "$@.part" "https://taglib.org/releases/$(TAGLIB).tar.gz"
	echo "$(SHA256)  $@.part" | shasum -a 256 -c -
	mv "$@.part" "$@"

$(LIB): $(ARCHIVE) Makefile taglib-measurements.patch measurements.h
	tar -xzf "$<" -C local
	patch -d local/$(TAGLIB)/taglib/matroska/ebml -p1 < taglib-measurements.patch
	cp measurements.h local/$(TAGLIB)/taglib/matroska/ebml/
	cmake -S local/$(TAGLIB) -B local/build-$(VERSION) -G Ninja \
		-DCMAKE_INSTALL_PREFIX="$(CURDIR)/local" -DCMAKE_INSTALL_LIBDIR=lib \
		-DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF \
		-DBUILD_BINDINGS=OFF -DCMAKE_BUILD_TYPE=Release -DTRACE_IN_RELEASE=ON
	cmake --build local/build-$(VERSION) --parallel $(JOBS) --target install

checkmkv: checkmkv.cpp $(LIB) Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Ilocal/include/taglib \
		-o "$@" "$<" $(LDFLAGS) $(LIB) -lz

install: build
	mkdir -p "$(BINDIR)"
	install -m 755 checkmkv "$(BINDIR)/checkmkv"

clean:
	rm -rf local checkmkv
