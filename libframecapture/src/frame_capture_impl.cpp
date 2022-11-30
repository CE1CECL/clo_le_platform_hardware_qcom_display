/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "frame_capture_impl.h"

#define __CLASS__ "FrameCaptureImpl"

namespace sdm {

FrameCaptureImpl::FrameCaptureImpl(DisplayInterface *display_intf,
                                   BufferAllocator *buffer_allocator,
                                   BufferSyncHandler *sync_handler)
  :display_intf_(display_intf), buffer_allocator_(buffer_allocator), sync_handler_(sync_handler) {}

int FrameCaptureImpl::Init() {
  // Connect to Dbus server

  return 0;
}

}  // namespace sdm
