/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __FRAME_CAPTURE_INTF_H__
#define __FRAME_CAPTURE_INTF_H__

#include <core/buffer_allocator.h>
#include <core/display_interface.h>

namespace sdm {
enum SessionType {
  kSessionSecure,
  kSessionNonSecure,
  kSessionNone,
};

class FrameCaptureIntf {
 public:
  static int Create(DisplayInterface *display_intf, BufferAllocator *buffer_allocator,
                    BufferSyncHandler *sync_handler, FrameCaptureIntf **intf);
  static int Destroy(FrameCaptureIntf *intf);
  virtual void NotifyCwbDone(int32_t status, const LayerBuffer& buffer) = 0;
  virtual void SetSessionType(SessionType session_type) = 0;
 private:
  virtual int Init() = 0;
  virtual int DeInit() = 0;
};

}  // namespace sdm
#endif  // __FRAME_CAPTURE_INTF_H__
