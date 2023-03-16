/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <stdint.h>
#include <string>
#include <vector>
#include "display_client_impl.h"

DisplayClientImpl DisplayClientImpl::impl_;

int DisplayClientImpl::SendDisplayCommand(std::vector<std::string> arg) {
  DBusConnection *connection;
  std::string data_pkt = "";
  for (int i = 0; i < arg.size(); i++) {
    data_pkt += arg[i] + " ";
  }

  int32_t ret = -1;
  dbus_error_init(&dbus_error_);
  connection = dbus_bus_get(DBUS_BUS_SYSTEM, &dbus_error_);

  if (dbus_error_is_set(&dbus_error_)) {
    LogDbusError("dbus_bus_get");
    return ret;
  }

  if (!connection) {
    return ret;
  }

  if (dbus_validate_bus_name(SERVER_BUS_NAME, &dbus_error_) == false) {
    return ret;
  }

  DBusMessage *message = nullptr;
  message = dbus_message_new_method_call(SERVER_BUS_NAME, SERVER_OBJECT_PATH_NAME,
                                         INTERFACE_NAME, METHOD_NAME);
  if (message == nullptr) {
    fprintf(stderr, "Error in dbus_message_new_method_call\n");
    return ret;
  }

  DBusMessageIter iter;
  dbus_message_iter_init_append(message, &iter);
  const char *ptr = data_pkt.c_str();
  if (!dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &ptr)) {
    LogDbusError("Error in dbus_message_iter_append_basic\n");
    return ret;
  }

  DBusPendingCall *pending_return = NULL;
  if (!dbus_connection_send_with_reply(connection, message, &pending_return, -1)) {
    LogDbusError("Error in dbus_connection_send_with_reply\n");
    return ret;
  }

  if (pending_return == NULL) {
    LogDbusError("Pending return is NULL");
    return ret;
  }

  dbus_connection_flush(connection);
  dbus_message_unref(message);
  dbus_pending_call_block(pending_return);

  DBusMessage *reply;
  if ((reply = dbus_pending_call_steal_reply(pending_return)) == NULL) {
    LogDbusError("Error in dbus_pending_call_steal_reply");
    return ret;
  }
  dbus_pending_call_unref(pending_return);

  if (!dbus_message_get_args(reply, &dbus_error_, DBUS_TYPE_INT32,
                            &ret, DBUS_TYPE_INVALID)) {
    LogDbusError("Did not get arguments in reply\n");
    return ret;
  }

  if (dbus_error_is_set(&dbus_error_)) {
    LogDbusError("dbus_message_get_args ");
    return ret;
  }

  dbus_message_unref(reply);

  if (dbus_error_is_set(&dbus_error_)) {
    LogDbusError("Failed to release bus connection error:");
    return ret;
  }
  dbus_error_free(&dbus_error_);

  return ret;
}

void DisplayClientImpl::LogDbusError(char *str) {
  fprintf(stderr, "%s: %s\n", str, dbus_error_.message);
  dbus_error_free(&dbus_error_);
}
