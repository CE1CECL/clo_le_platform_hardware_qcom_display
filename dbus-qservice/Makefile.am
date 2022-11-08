dbus_h_sources = ${srcdir}/server/qservice.h
dbus_includedir = $(includedir)
dbus_include_HEADERS = $(dbus_h_sources)

AM_CFLAGS = -Wundef -Wstrict-prototypes -Wno-trigraphs
AM_CFLAGS+= -I./server

AM_CPPFLAGS = -Wundef -Wstrict-prototypes -Wno-trigraphs
AM_CPPFLAGS+= -I./server

lib_LTLIBRARIES  = libdbusqservice.la

libdbusqservice_la_CFLAGS = $(AM_CFLAGS)
libdbusqservice_la_CPPFLAGS = $(AM_CFLAGS) @DBUS_CFLAGS@
libdbusqservice_la_CPPFLAGS += -I$(srcdir)/server/ @DBUS_CFLAGS@
libdbusqservice_la_CPPFLAGS += -I$(srcdir)/../libdebug
libdbusqservice_la_LIBADD = ../libdebug/libdisplaydebug.la
libdbusqservice_la_LDFLAGS = -shared -avoid-version -lm -ldl -lcutils @DBUS_LIBS@
libdbusqservice_la_SOURCES = server/qservice_impl.cpp

bin_PROGRAMS = displaydbusclient
displaydbusclient_SOURCES = client/client.cpp
displaydbusclient_CFLAGS = $(AM_CFLAGS) @DBUS_CFLAGS@
displaydbusclient_CPPFLAGS = $(AM_CFLAGS) @DBUS_CFLAGS@
displaydbusclient_LDADD = @DBUS_LIBS@
