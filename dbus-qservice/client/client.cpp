/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <dbus/dbus.h>
#include <string>

const char *const INTERFACE_NAME = "display.dbus.interface";
const char *const SERVER_BUS_NAME = "display.dbus.server";
const char *const CLIENT_BUS_NAME = "display.dbus.client";
const char *const SERVER_OBJECT_PATH_NAME = "/display/server";
const char *const CLIENT_OBJECT_PATH_NAME = "/display/client";
const char *const METHOD_NAME = "Trigger";

DBusError dbus_error;
void LogDbusError(char *str);

int main(int argc, char **argv) {
  char *value = getenv("DBUS_SESSION_BUS_ADDRESS");
  if (!value) {
    fprintf(stderr, "DBUS_SESSION_BUS_ADDRESS is not exported!! "
                     "Please export DBUS_SESSION_BUS_ADDRESS inside SHELL\n");
    return 0;
  }

  DBusConnection *connection;
  int ret;
  std::string data_pkt = "";
  if (argc < 2) {
    fprintf(stderr, "invalid arguments\n");
    return -1;
  }

  for (int i = 1; i < argc; i++) {
    std::string arg = argv[i];
    data_pkt += arg + " ";
  }

  dbus_error_init(&dbus_error);
  connection = dbus_bus_get(DBUS_BUS_SESSION, &dbus_error);

  if (dbus_error_is_set(&dbus_error)) {
    LogDbusError("dbus_bus_get");
    return -1;
  }

  if (!connection)
    return -1;

  // Get a well known name
  ret = dbus_bus_request_name(connection, CLIENT_BUS_NAME, 0, &dbus_error);
  if (ret != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER) {
    fprintf(stderr, "Dbus: not primary owner, ret = %d\n", ret);
    return -1;
  }

  if (dbus_error_is_set(&dbus_error)) {
    LogDbusError("dbus_bus_get");
    return -1;
  }

  DBusMessage *message;
  if ((message = dbus_message_new_method_call(SERVER_BUS_NAME, SERVER_OBJECT_PATH_NAME,
                                              INTERFACE_NAME, METHOD_NAME)) == NULL) {
    fprintf(stderr, "Error in dbus_message_new_method_call\n");
    return -1;
  }

  DBusMessageIter iter;
  dbus_message_iter_init_append(message, &iter);
  const char *ptr = data_pkt.c_str();
  if (!dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &ptr)) {
    LogDbusError("Error in dbus_message_iter_append_basic\n");
    return -1;
  }

  DBusPendingCall *pending_return;
  if (!dbus_connection_send_with_reply(connection, message, &pending_return, -1)) {
    LogDbusError("Error in dbus_connection_send_with_reply\n");
    return -1;
  }

  if (pending_return == NULL) {
    LogDbusError("pending return is NULL");
    return -1;
  }

  dbus_connection_flush(connection);
  dbus_message_unref(message);
  dbus_pending_call_block(pending_return);

  DBusMessage *reply;
  if ((reply = dbus_pending_call_steal_reply(pending_return)) == NULL) {
    LogDbusError("Error in dbus_pending_call_steal_reply");
    return -1;
  }
  dbus_pending_call_unref(pending_return);

  char *response;
  if (dbus_message_get_args(reply, &dbus_error, DBUS_TYPE_STRING,
                            &response, DBUS_TYPE_INVALID)) {
    fprintf(stderr, "%s\n", response);
  } else {
    LogDbusError("Did not get arguments in reply\n");
    return -1;
  }
  dbus_message_unref(reply);

  if (dbus_bus_release_name(connection, CLIENT_BUS_NAME, &dbus_error) == -1) {
    LogDbusError("Error in dbus_bus_release_name\n");
    return -1;
  }

  return 0;
}

void LogDbusError(char *str) {
  fprintf(stderr, "%s: %s\n", str, dbus_error.message);
  dbus_error_free(&dbus_error);
}
