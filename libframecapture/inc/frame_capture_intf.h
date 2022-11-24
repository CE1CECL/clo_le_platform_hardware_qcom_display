/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __FRAME_CAPTURE_INTF_H__
#define __FRAME_CAPTURE_INTF_H__

#include <core/buffer_allocator.h>
#include <core/display_interface.h>

namespace sdm {

class FrameCaptureIntf {
 public:
  static int Create(DisplayInterface *display_intf, BufferAllocator *buffer_allocator,
                    BufferSyncHandler *sync_handler, FrameCaptureIntf **intf);
  static int Destroy(FrameCaptureIntf *intf);
};

}  // namespace sdm
#endif  // __FRAME_CAPTURE_INTF_H__
