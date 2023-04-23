dbus_h_sources = ${srcdir}/libdbusqservice/qservice.h
dbus_h_sources += ${srcdir}/libdbusclient/display_client.h
dbus_includedir = $(includedir)
dbus_include_HEADERS = $(dbus_h_sources)

AM_CFLAGS = -Wundef -Wstrict-prototypes -Wno-trigraphs
AM_CFLAGS+= -I./libdbusqservice
AM_CFLAGS+= -I./libdbusclient

AM_CPPFLAGS = -Wundef -Wstrict-prototypes -Wno-trigraphs
AM_CPPFLAGS+= -I./libdbusqservice
AM_CPPFLAGS+= -I./libdbusclient

lib_LTLIBRARIES  = libdbusqservice.la libdisplayclient.la

libdbusqservice_la_CFLAGS = $(AM_CFLAGS)
libdbusqservice_la_CPPFLAGS = $(AM_CFLAGS) @DBUS_CFLAGS@
libdbusqservice_la_CPPFLAGS += -I$(srcdir)/libdbusqservice @DBUS_CFLAGS@
libdbusqservice_la_CPPFLAGS += -I$(srcdir)/../libdebug
libdbusqservice_la_LIBADD = ../libdebug/libdisplaydebug.la
libdbusqservice_la_LDFLAGS = -shared -avoid-version -lm -ldl -lcutils @DBUS_LIBS@
libdbusqservice_la_SOURCES = libdbusqservice/qservice_impl.cpp

libdisplayclient_la_CFLAGS = $(AM_CFLAGS)
libdisplayclient_la_CPPFLAGS = $(AM_CFLAGS) @DBUS_CFLAGS@
libdisplayclient_la_CPPFLAGS += -I$(srcdir)/libdbusclient @DBUS_CFLAGS@
libdisplayclient_la_LDFLAGS = -shared -avoid-version -lm -ldl -lcutils @DBUS_LIBS@
libdisplayclient_la_SOURCES = libdbusclient/display_client_impl.cpp \
                              libdbusclient/display_client.cpp

bin_PROGRAMS = displaydbusclient
displaydbusclient_SOURCES = client/client.cpp
displaydbusclient_CFLAGS = $(AM_CFLAGS) -I$(srcdir)/libdbusclient
displaydbusclient_CPPFLAGS = $(AM_CPPFLAGS) -I$(srcdir)/libdbusclient @DBUS_CFLAGS@
displaydbusclient_LDADD = libdisplayclient.la

server_confdir = /etc/dbus-1/system.d/
dist_server_conf_DATA = displayserver.conf
