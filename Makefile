VERSION := 2.3.2
TAGLIB := taglib-$(VERSION)
ARCHIVE := local/$(TAGLIB).tar.gz
SHA256 := 3ca2d8afaa7f1cf7f6ed10e511ebc368bfacd6dcaa3dbfa690b89e502e8963dc
PREFIX := local/install-$(VERSION)
LIB := $(PREFIX)/lib/libtag.a
EBML := local/$(TAGLIB)/taglib/matroska/ebml
BINDIR := $(HOME)/bin
JOBS := 4

.PHONY: all build install clean

all: install

build: checkmkv

ifeq ($(VERSION),master)
PATCH := taglib-master.patch
REPO := local/taglib-git
.PHONY: fetch-master
$(ARCHIVE): fetch-master
	@if test -d $(REPO)/.git; then \
		git -C $(REPO) pull --ff-only --recurse-submodules; \
	else \
		git clone --depth 1 --branch master --recurse-submodules https://github.com/taglib/taglib.git $(REPO); \
	fi
	git -C $(REPO) rev-parse HEAD > "$@.commit.tmp"
	@if ! test -f "$@" || ! cmp -s "$@.commit.tmp" "$@.commit"; then \
		tar --exclude=.git -czf "$@.part" -C $(REPO) . && \
		mv "$@.part" "$@" && mv "$@.commit.tmp" "$@.commit"; \
	fi
else
PATCH := taglib-release.patch
$(ARCHIVE):
	mkdir -p local
	curl -fL --retry 3 -o "$@.part" "https://taglib.org/releases/$(TAGLIB).tar.gz"
	echo "$(SHA256)  $@.part" | shasum -a 256 -c -
	mv "$@.part" "$@"
endif

$(LIB): $(ARCHIVE) Makefile taglib-measurements.patch $(PATCH) measurements.h
	mkdir -p local/$(TAGLIB)
	tar -xzf "$<" -C local/$(TAGLIB) $(if $(filter master,$(VERSION)),,--strip-components=1)
	patch -d $(EBML) -p1 < taglib-measurements.patch
	patch -d $(EBML) -p1 < $(PATCH)
	cp measurements.h $(EBML)/
	cmake -S local/$(TAGLIB) -B local/build-$(VERSION) -G Ninja \
		-DCMAKE_INSTALL_PREFIX="$(CURDIR)/$(PREFIX)" -DCMAKE_INSTALL_LIBDIR=lib \
		-DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF \
		-DBUILD_BINDINGS=OFF -DCMAKE_BUILD_TYPE=Release -DTRACE_IN_RELEASE=ON
	cmake --build local/build-$(VERSION) --parallel $(JOBS) --target install

.PHONY: checkmkv
checkmkv: $(PREFIX)/checkmkv
	@cmp -s "$<" "$@" || cp "$<" "$@"

$(PREFIX)/checkmkv: checkmkv.cpp measurements.h $(LIB) Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -I$(PREFIX)/include/taglib \
		-o "$@" "$<" $(LDFLAGS) $(LIB) -lz

install: build
	mkdir -p "$(BINDIR)"
	install -m 755 checkmkv "$(BINDIR)/checkmkv"

clean:
	rm -rf local checkmkv
