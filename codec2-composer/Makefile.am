HEADER_PATH = ${srcdir}/include

cpp_sources = src/composer_display_intf.cpp \
              src/composer_display_impl.cpp \
              src/composer_buffer_allocator.cpp \
              src/composer_buffer_sync_handler.cpp \
              src/composer_debugger.cpp \
              src/composer_dbus_handler.cpp

comppser_includedir = $(includedir)/
comppser_include_HEADERS = $(HEADER_PATH)/composer_display_intf.h

lib_LTLIBRARIES = libdisplaycomposer.la
libdisplaycomposer_la_CC = @CC@
libdisplaycomposer_la_SOURCES = $(cpp_sources)
libdisplaycomposer_la_CFLAGS = $(COMMON_CFLAGS) -DLOG_TAG=\"SDM\"
libdisplaycomposer_la_CPPFLAGS = $(AM_CPPFLAGS)
libdisplaycomposer_la_LIBADD = ../sdm/libs/utils/libsdmutils.la
libdisplaycomposer_la_LIBADD += ../sdm/libs/core/libsdmcore.la ../libframecapture/libframecapture.la
libdisplaycomposer_la_LIBADD += ../dbus-qservice/libdbusqservice.la
libdisplaycomposer_la_LIBADD +=  -ldl -ldisplaydebug
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../include
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../libdebug
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../sdm/include/
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/include
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/src
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../libframecapture/inc
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../dbus-qservice/libdbusqservice
libdisplaycomposer_la_CPPFLAGS += -I$(srcdir)/../dbus-qservice/libdbusclient
libdisplaycomposer_la_LDFLAGS = -shared -avoid-version @LIBUTILS_LIBS@ @LIBCUTILS_LIBS@ @LIBLOG_LIBS@ -lgbm -lsync
