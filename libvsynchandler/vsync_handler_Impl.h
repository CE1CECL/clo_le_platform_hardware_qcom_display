/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __VSYNC_HANDLER_IMPL_H__
#define __VSYNC_HANDLER_IMPL_H__

#include <stdlib.h>
#include <fcntl.h>
#include <time.h>
#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <bits/stdc++.h>
#include <sys/types.h>
#include <linux/fb.h>
#include <sys/resource.h>
#include <sys/prctl.h>
#include <unordered_set>
#include <condition_variable>
#include <string>
#include "vsync_handler.h"

class VsyncHandlerImpl : public VsyncHandler {
 public:
  virtual ~VsyncHandlerImpl() {}
  int RegisterCallback(VsyncCallbackHandler *context) override;
  int UnRegisterCallback(VsyncCallbackHandler *context) override;
  static VsyncHandlerImpl *Get();
  static std::mutex mtx_;

 protected:
  VsyncHandlerImpl() {}

 private:
  static void *VsyncThread(void *context);
  static void VsyncHandlerCallback(int fd, unsigned int sequence, unsigned int tv_sec,
                                   unsigned int tv_usec, void *data);
  int StartVsyncThread();
  int InitializeVsync();
  int RegisterVsync();
  int HandleVsync();
  void *VsyncThreadHandler();
  int GetProperty(const char *property_name, bool *prop_val);

  static VsyncHandlerImpl *vsync_impl_;
  std::unordered_set<VsyncCallbackHandler *> client_ctx_ = {};
  pollfd vsync_fd_ = {};
  pthread_t vsync_thread_{};
  bool vsync_thread_running_ = false;
  std::condition_variable client_cv;
};

#endif  // __VSYNC_HANDLER_IMPL_H__
