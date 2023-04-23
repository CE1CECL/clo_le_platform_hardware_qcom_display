/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __DISPLAY_CLIENT_IMPL_H__
#define __DISPLAY_CLIENT_IMPL_H__

#include <unistd.h>
#include <dbus/dbus.h>
#include <string>
#include <vector>

class DisplayClientImpl {
 public:
  static DisplayClientImpl &GetInstance() {return impl_;}
  int SendDisplayCommand(std::vector<std::string> arg);

 private:
  void LogDbusError(char *str);
  DBusError dbus_error_;
  static DisplayClientImpl impl_;
  const char *const INTERFACE_NAME = "display.dbus.interface";
  const char *const SERVER_BUS_NAME = "display.dbus.server";
  const char *const SERVER_OBJECT_PATH_NAME = "/display/server";
  const char *const METHOD_NAME = "Trigger";
};
#endif  // __DISPLAY_CLIENT_IMPL_H__

