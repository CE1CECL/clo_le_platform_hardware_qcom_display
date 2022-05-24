h_sources = metadata_handler.h

cpp_sources = metadata_handler.cpp

library_includedir = $(includedir)
library_include_HEADERS = $(h_sources)

lib_LTLIBRARIES = libmetadatahandler.la
libmetadatahandler_la_CC = @CC@
libmetadatahandler_la_SOURCES = $(cpp_sources)
libmetadatahandler_la_CFLAGS = $(COMMON_CFLAGS) -DLOG_TAG=\"SDM\"
libmetadatahandler_la_CPPFLAGS = $(AM_CPPFLAGS)
libmetadatahandler_la_LIBADD = -ldl
libmetadatahandler_la_LDFLAGS = -shared -avoid-version @LIBUTILS_LIBS@ @LIBCUTILS_LIBS@
libmetadatahandler_la_LDFLAGS += @LIBLOG_LIBS@

pkgconfigdir = $(libdir)/pkgconfig
pkgconfig_DATA = libmetadatahandler.pc

bin_PROGRAMS = metadatatest
metadatatest_SOURCES = test/metadatatest.cpp
metadatatest_LDADD = libmetadatahandler.la
