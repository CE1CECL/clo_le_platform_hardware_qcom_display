/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __VSYNC_HANDLER_H__
#define __VSYNC_HANDLER_H__

#include <stdlib.h>

static const char *enable_logs = "vsyncutils.enable.log";

class VsyncCallbackHandler {
 public:
  /*! @brief Event handler for vsync event. */
  virtual void OnVsync(uint64_t timestamp_us) = 0;

 protected:
  virtual ~VsyncCallbackHandler() { }
};

class VsyncHandler {
 public:
  virtual int RegisterCallback(VsyncCallbackHandler *context) = 0;
  virtual int UnRegisterCallback(VsyncCallbackHandler *context) = 0;
  static VsyncHandler *GetInstance();
 protected:
  virtual ~VsyncHandler() {}
  VsyncHandler() {}
};

#endif  // __VSYNC_HANDLER_H__
