/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __FRAME_CAPTURE_IMPL_H__
#define __FRAME_CAPTURE_IMPL_H__

#include <debug_handler.h>
#include "frame_capture_intf.h"

namespace sdm {

class FrameCaptureImpl : public FrameCaptureIntf {
 public:
  FrameCaptureImpl(DisplayInterface *display_intf, BufferAllocator *buffer_allocator,
                   BufferSyncHandler *sync_handler);
  int Init();

 private:
  DisplayInterface *display_intf_ = nullptr;
  BufferAllocator *buffer_allocator_ = nullptr;
  BufferSyncHandler *sync_handler_ = nullptr;
};

}  // namespace sdm
#endif  // __FRAME_CAPTURE_IMPL_H__
