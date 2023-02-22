/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __DBUS_QSERVICE_H__
#define __DBUS_QSERVICE_H__

#include <vector>

class CallbackQService {
 public:
  virtual int ProcessData(int opcode, std::vector<char *> data) = 0;
};

class DbusQservice {
 public:
  static DbusQservice &GetInstance();
  virtual int Connect(CallbackQService *obj) = 0;
  virtual void Disconnect() = 0;
};

#endif  // __DBUS_QSERVICE_H__
