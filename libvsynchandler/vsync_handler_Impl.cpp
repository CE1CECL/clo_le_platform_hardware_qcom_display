/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <inttypes.h>
#include <bits/stdc++.h>
#include <cutils/properties.h>
#include <xf86drm.h>
#include <unistd.h>
#include <vsync_handler.h>
#include <mutex>
#include "vsync_handler_Impl.h"
#include "debug_handler.h"

bool log_entry_exit_enable = false;
#define LOG_ENTRY() { \
  if (log_entry_exit_enable) \
    printf(">> %s\n", __func__); \
}

#define LOG_EXIT() { \
  if (log_entry_exit_enable) \
    printf("<< %s\n", __func__); \
}

VsyncHandlerImpl *VsyncHandlerImpl::vsync_impl_ = nullptr;
std::mutex VsyncHandlerImpl::mtx_;

VsyncHandler *VsyncHandler::GetInstance() {
  std::scoped_lock lock(VsyncHandlerImpl::mtx_);
  return VsyncHandlerImpl::Get();
}

VsyncHandlerImpl *VsyncHandlerImpl::Get() {
  if (vsync_impl_) {
    return vsync_impl_;
  }

  VsyncHandlerImpl *vsync_impl = new VsyncHandlerImpl();
  if (!vsync_impl) {
    return nullptr;
  }

  vsync_impl->GetProperty(enable_logs, &log_entry_exit_enable);
  int error = vsync_impl->InitializeVsync();
  if (error != 0) {
    printf("error InitializeVsync\n");
    delete vsync_impl;
    return nullptr;
  }

  error = vsync_impl->StartVsyncThread();
  if (error != 0) {
    printf("error StartVsyncThread\n");
    delete vsync_impl;
    return nullptr;
  }
  vsync_impl_ = vsync_impl;

  return vsync_impl_;
}

int VsyncHandlerImpl::InitializeVsync() {
  LOG_ENTRY();
  vsync_fd_.fd = drmOpen("msm_drm", nullptr);
  if (vsync_fd_.fd < 0) {
    printf("vsyc fd failed to open\n");
    return -1;
  }

  if (drmIsMaster(vsync_fd_.fd)) {
    // display won't come up if drm master is not acquired by display
    if (drmDropMaster(vsync_fd_.fd)) {
      printf("Not able to drop master access\n");
      return -1;
    }
  }
  vsync_fd_.events = POLLIN | POLLPRI | POLLERR;
  LOG_EXIT();
  return 0;
}

int VsyncHandlerImpl::RegisterVsync() {
  LOG_ENTRY();
  drmVBlank vblank {};
  vblank.request.type = (drmVBlankSeqType)(DRM_VBLANK_RELATIVE | DRM_VBLANK_EVENT);
  vblank.request.sequence = 1;
  // DRM hack to pass in context to unused field signal. Driver will write this to the node being
  // polled on, and will be read as part of drm event handling and sent to handler
  vblank.request.signal = reinterpret_cast<uint64_t>(this);
  int error = drmWaitVBlank(vsync_fd_.fd, &vblank);
  if (error < 0) {
    printf("drmWaitVBlank failed with err %d\n", errno);
    return error;
  }
  LOG_EXIT();
  return 0;
}

int VsyncHandlerImpl::GetProperty(const char *property_name, bool *prop_val) {
  char value[PROPERTY_VALUE_MAX];
  if (property_get(property_name, value, NULL) > 0) {
    *prop_val = atoi(value);
    return 0;
  }

  return -1;
}

int VsyncHandlerImpl::RegisterCallback(VsyncCallbackHandler *context) {
  LOG_ENTRY();
  if (context == nullptr) {
    printf("Invalid vsync handler\n");
    return -1;
  }

  {
    std::unique_lock<std::mutex> lock(VsyncHandlerImpl::mtx_);
    client_ctx_.insert(context);
    client_cv.notify_all();
    printf("Total client connected : %d\n", client_ctx_.size());
  }

  LOG_EXIT();
  return 0;
}

int VsyncHandlerImpl::UnRegisterCallback(VsyncCallbackHandler *context) {
  LOG_ENTRY();
  if (context == nullptr) {
    printf("Invalid vsync handler Can not unregister \n");
    return -1;
  }

  {
    std::scoped_lock lock(VsyncHandlerImpl::mtx_);
    auto it = std::find(client_ctx_.begin(), client_ctx_.end(), context);
    if (it == client_ctx_.end()) {
      printf("Client was not registered before \n");
      return -1;
    }

    client_ctx_.erase(it);
    client_cv.notify_all();
    printf("Client unregistered. Total client connected : %d\n", client_ctx_.size());
  }

  LOG_EXIT();
  return 0;
}

void VsyncHandlerImpl::VsyncHandlerCallback(int fd, unsigned int sequence, unsigned int tv_sec,
                                        unsigned int tv_usec, void *data) {
  LOG_ENTRY();
  /* // Below code contains time difference between two vsyncs debugging.
  int64_t timestamp = (int64_t)(tv_sec)*1000000000 + (int64_t)(tv_usec)*1000;
  struct timespec res;
  clock_gettime(CLOCK_MONOTONIC, &res);
  uint64_t nowMs = ((uint64_t)1000000000*res.tv_sec + (uint64_t)(res.tv_nsec));
  printf ("time differnce %lld \n" , (nowMs - timestamp)/1000000); */

  {
    std::scoped_lock lock(VsyncHandlerImpl::mtx_);
    for (auto it : VsyncHandlerImpl::Get()->client_ctx_) {
      it->OnVsync();
    }
  }

  LOG_EXIT();
}

int VsyncHandlerImpl::HandleVsync() {
  LOG_ENTRY();
  drmEventContext event = {};
  event.version = DRM_EVENT_CONTEXT_VERSION;
  event.vblank_handler = &VsyncHandlerImpl::VsyncHandlerCallback;
  int error = drmHandleEvent(vsync_fd_.fd, &event);
  if (error != 0) {
    printf("drmHandleEvent failed: %d\n", error);
  }

  LOG_EXIT();
  return 0;
}


void* VsyncHandlerImpl::VsyncThreadHandler() {
  LOG_ENTRY();
  prctl(PR_SET_NAME, "vsync_thread", 0, 0, 0);
  setpriority(PRIO_PROCESS, 0, -9 /*Thread Priority Urgent*/);
  // Real Time task with lowest priority.

  while (vsync_thread_running_) {
    {
      std::unique_lock<std::mutex> lock(VsyncHandlerImpl::mtx_);
      if (client_ctx_.size() == 0) {
        client_cv.wait(lock);
        if (client_ctx_.size() == 0) continue;
      }
    }

    int error = RegisterVsync();
    if (error != 0) {
      continue;
    }

    error = poll(&vsync_fd_, 1, -1);
    if (error <= 0) {
      printf("poll failed. error = %s \n", strerror(errno));
      continue;
    }
    HandleVsync();
  }

  LOG_EXIT();
  return NULL;
}

void* VsyncHandlerImpl::VsyncThread(void *arg) {
  LOG_ENTRY();
  VsyncHandlerImpl *impl = reinterpret_cast<VsyncHandlerImpl*>(arg);
  if (impl) {
    return impl->VsyncThreadHandler();
  }
  LOG_EXIT();
  return NULL;
}

int VsyncHandlerImpl::StartVsyncThread() {
  LOG_ENTRY();
  if (vsync_thread_running_) {
    return 0;
  }
  if (pthread_create(&vsync_thread_, NULL, &VsyncThread, this) != 0) {
    printf("Error starting thread: %s \n", strerror(errno));
    return -1;
  }
  vsync_thread_running_ = true;
  LOG_EXIT();
  return 0;
}
