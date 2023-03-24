/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __DBUS_QSERVICE_IMPL_H__
#define __DBUS_QSERVICE_IMPL_H__

#include <dbus/dbus.h>
#include <pthread.h>
#include <errno.h>
#include "qservice.h"

class DbusQserviceImpl :public DbusQservice {
 public:
  int Connect(CallbackQService *obj);
  void Disconnect();
  static DbusQserviceImpl & Get() {return impl;}

 private:
  int StartDbusServer();
  void LogDbusError(char *str);
  static void *HandleDbusThread(void *context);
  int DbusReqHandler();
  int ExecuteData(char *input_data);

  CallbackQService *mclient = nullptr;
  pthread_t handle_dbus_req_{};
  DBusConnection *connection_;
  static DbusQserviceImpl impl;
  bool server_running_ = false;

  const char *const INTERFACE_NAME = "display.dbus.interface";
  const char *const SERVER_BUS_NAME = "display.dbus.server";
  const char *const OBJECT_PATH_NAME = "/display/server";
  const char *const METHOD_NAME = "Trigger";
};

#endif  // __DBUS_QSERVICE_IMPL_H__
