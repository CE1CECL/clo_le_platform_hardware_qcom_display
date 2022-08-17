h_sources = vsync_handler.h

cpp_sources = vsync_handler_Impl.cpp

library_includedir = $(includedir)
library_include_HEADERS = $(h_sources)

lib_LTLIBRARIES = libvsynchandler.la
libvsynchandler_la_CC = @CC@
libvsynchandler_la_SOURCES = $(cpp_sources)
libvsynchandler_la_CFLAGS = $(COMMON_CFLAGS) -DLOG_TAG=\"SDM\"
libvsynchandler_la_CPPFLAGS = $(AM_CPPFLAGS)
libvsynchandler_la_CPPFLAGS += -I$(srcdir)/../libdebug
libvsynchandler_la_CPPFLAGS +=  @LIBDRM_CFLAGS@
libvsynchandler_la_CPPFLAGS +=  --no-undefined -Wall -Werror -Wno-format
libvsynchandler_la_CXXFLAGS = -std=c++17
libvsynchandler_la_LIBADD = -ldl ../libdebug/libdisplaydebug.la -lcutils
libvsynchandler_la_LDFLAGS = -shared -avoid-version -ldrm

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = libvsynchandler.pc