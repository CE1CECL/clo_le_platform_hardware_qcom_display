/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_BUFFER_ALLOCATOR_H__
#define __COMPOSER_BUFFER_ALLOCATOR_H__

#include <fcntl.h>
#include <string.h>
#include <errno.h>

#include <core/buffer_allocator.h>
#include <core/layer_stack.h>
#include <gbm.h>
#include <gbm_priv.h>
#include "composer_debugger.h"

namespace sdm {

class DisplayHalBufferAllocator : public BufferAllocator {
 public:
  DisplayHalBufferAllocator();
  ~DisplayHalBufferAllocator();

  int AllocateBuffer(BufferInfo *buffer_info);
  int FreeBuffer(BufferInfo *buffer_info);
  uint32_t GetBufferSize(BufferInfo *buffer_info);

  int GetAllocatedBufferInfo(const BufferConfig &buffer_config,
                             AllocatedBufferInfo *allocated_buffer_info);
  int GetBufferLayout(const AllocatedBufferInfo &buf_info, uint32_t stride[4], uint32_t offset[4],
                      uint32_t *num_planes);
  int SetBufferInfo(LayerBufferFormat format, uint32_t *target, uint64_t *flags);

 private:
  bool IsFormatVideo(uint32_t fmt);
  bool IsVideoFormatLinear(uint32_t fmt, uint32_t ubwc_status);
  bool IsVideoFormatUBWC(uint32_t fmt, uint32_t ubwc_status);

  struct gbm_device *gbm_ = nullptr;
  int drm_fd_ = -1;
};

}  // namespace sdm
#endif  // __COMPOSER_BUFFER_ALLOCATOR_H__

