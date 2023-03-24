/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <unistd.h>
#include <string.h>
#include <qservice.h>
#include <debug_handler.h>
#include <string>
#include <vector>

#include "qservice_impl.h"

#define __CLASS__ "DbusQservice"

DBusError dbus_error;
DbusQserviceImpl DbusQserviceImpl::impl;

DbusQservice & DbusQservice::GetInstance() {
  return DbusQserviceImpl::Get();
}

int DbusQserviceImpl::Connect(CallbackQService *obj) {
  if (!obj) {
    return -1;
  }

  char *value = getenv("DBUS_SESSION_BUS_ADDRESS");
  if (!value) {
    DLOGW("Can not start Dbus server!! Please export DBUS_SESSION_BUS_ADDRESS inside SHELL");
    return 0;
  }

  mclient = obj;
  int ret = StartDbusServer();
  if (ret) {
    DLOGE("Failed to start Dbus server");
    return -1;
  }

  return 0;
}

void DbusQserviceImpl::Disconnect() {
  mclient = nullptr;
}

int DbusQserviceImpl::ExecuteData(char *input_data) {
  std::vector<char *> in_data;
  // convert char * to vector<char *> with delimiter " "
  char *token = nullptr;
  while ((token = strtok_r(input_data, " ", &input_data))) {
    in_data.push_back(token);
  }

  int opcode = atoi(in_data[0]);
  if (!opcode) {
    return -1;
  }

  in_data.erase(in_data.begin());
  if (!mclient) {
    DLOGE("client is not connected\n");
    return -1;
  }

  int ret = mclient->ProcessData(opcode, in_data);

  return ret;
}

int DbusQserviceImpl::DbusReqHandler() {
  // Handle request from clients
  while (1) {
    if (!dbus_connection_read_write_dispatch(connection_, -1)) {
      DLOGE("Not connected now.\n");
      return -1;
    }

    DBusMessage *message;

    if ((message = dbus_connection_pop_message(connection_)) == NULL) {
      DLOGE("Did not get message\n");
      continue;
    }

    bool ret = dbus_message_is_method_call(message, INTERFACE_NAME, METHOD_NAME);
    if (!ret) {
      continue;
    }

    char *input_data;
    ret = dbus_message_get_args(message, &dbus_error, DBUS_TYPE_STRING,
                                &input_data, DBUS_TYPE_INVALID);
    if (!ret) {
      LogDbusError("Error getting message");
      continue;
    }

    int error = ExecuteData(input_data);
    DBusMessage *reply;
    char answer[40] = {0};

    snprintf(answer, sizeof(answer), "%s", (error == 0) ? "SUCCESS" : "FAILED");
    if ((reply = dbus_message_new_method_return(message)) == NULL) {
      DLOGE("Error in dbus_message_new_method_return\n");
      continue;
    }

    DBusMessageIter iter;
    dbus_message_iter_init_append(reply, &iter);
    char *ptr = answer;
    if (!dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &ptr)) {
      DLOGE("Error in dbus_message_iter_append_basic\n");
      continue;
    }

    if (!dbus_connection_send(connection_, reply, NULL)) {
      DLOGE("Error in dbus_connection_send\n");
      continue;
    }

    dbus_connection_flush(connection_);
    dbus_message_unref(reply);
  }

  return 0;
}

void * DbusQserviceImpl::HandleDbusThread(void *arg) {
  DbusQserviceImpl *service = reinterpret_cast<DbusQserviceImpl *>(arg);
  if (service) {
    service->DbusReqHandler();
  }

  return nullptr;
}

int DbusQserviceImpl::StartDbusServer() {
  if (server_running_) {
    return 0;
  }
  dbus_error_init(&dbus_error);
  connection_ = dbus_bus_get(DBUS_BUS_SESSION, &dbus_error);

  if (dbus_error_is_set(&dbus_error)) {
    LogDbusError("dbus_bus_get");
    return -1;
  }

  if (!connection_) {
    DLOGE("Dbus: connection is not established");
    return -1;
  }

  int ret = dbus_bus_request_name(connection_, SERVER_BUS_NAME, DBUS_NAME_FLAG_DO_NOT_QUEUE,
                                  &dbus_error);

  if (dbus_error_is_set(&dbus_error)) {
    LogDbusError("dbus_bus_request_name");
    return -1;
  }

  if (ret != DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER) {
    DLOGE("Dbus: not primary owner, ret = %d\n", ret);
    return -1;
  }

  if (pthread_create(&handle_dbus_req_, NULL, &HandleDbusThread, this) != 0) {
    printf("Error starting thread: %s \n", strerror(errno));
    return -1;
  }
  server_running_ = true;

  return 0;
}

void DbusQserviceImpl::LogDbusError(char *str) {
  DLOGE("%s: %s\n", str, dbus_error.message);
  dbus_error_free(&dbus_error);
  exit(1);
}
