
# Build settings - may be overridden on the command line, e.g. make static ARCHFLAGS="-arch x86_64" INCLUDES="-I. -Iinclude" LIBDIR=build/libs
CXXFLAGS ?= -std=c++11 -O2
ARCHFLAGS ?=
INCLUDES ?= -I.
LIBDIR ?= /usr/local/lib

all:
	$(CXX) -dynamiclib $(CXXFLAGS) $(ARCHFLAGS) $(INCLUDES) src/*.cpp -lgif -limagequant -o shadron-gif.dylib

static:
	$(CXX) -dynamiclib $(CXXFLAGS) $(ARCHFLAGS) $(INCLUDES) src/*.cpp $(LIBDIR)/libgif.a $(LIBDIR)/libimagequant.a -o shadron-gif.dylib

install:
	mkdir -p ~/.config/Shadron/extensions
	cp -f shadron-gif.dylib ~/.config/Shadron/extensions/shadron-gif.dylib

clean:
	rm -f shadron-gif.dylib
