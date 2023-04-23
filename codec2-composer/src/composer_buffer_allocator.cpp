/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "composer_buffer_allocator.h"

#define __CLASS__ "DisplayHalBufferAllocator"

namespace sdm {

#define CHECK_GBM_INTF_INST()      if (gbm_ == NULL) { \
                                     DLOGE("ERROR: gbm_ instance doesn't exist");\
                                     return -1; \
                                   }

DisplayHalBufferAllocator::DisplayHalBufferAllocator() {
  drm_fd_ = open("/dev/dri/renderD128", O_RDWR);
  if (drm_fd_ < 0) {
    DLOGW("opening /dev/dri/renderD128 failed errno = %d, desc = %s", errno, strerror(errno));
  }

  gbm_ = gbm_create_device(drm_fd_);
  if (!gbm_) {
    DLOGE("opening gbm device with fd = %d failed", drm_fd_);
    return;
  }

  DLOGI("gbm device successfully created");
}

DisplayHalBufferAllocator::~DisplayHalBufferAllocator() {
  gbm_device_destroy(gbm_);
  close(drm_fd_);
  drm_fd_ = -1;
  gbm_ = NULL;
}

int DisplayHalBufferAllocator::AllocateBuffer(BufferInfo *buffer_info) {
  const BufferConfig &buffer_config = buffer_info->buffer_config;
  AllocatedBufferInfo *alloc_buffer_info = &buffer_info->alloc_buffer_info;
  uint32_t gbm_format = 0;
  uint64_t alloc_flags = 0;
  int error = SetBufferInfo(buffer_config.format, &gbm_format, &alloc_flags);
  if (error != 0) {
      return -1;
  }

  if (buffer_info->buffer_config.display_only_buffer) {
    alloc_flags |= GBM_BO_USAGE_NO_ALLIGNMENT;
  }

  struct gbm_bo *bo = gbm_bo_create(gbm_, buffer_config.width, buffer_config.height,
                                    gbm_format, alloc_flags);
  if (!bo) {
      DLOGE("Failed to allocate the gbm buffer");
      return -1;
  }
  buffer_info->private_data = static_cast<void *>(bo);
  alloc_buffer_info->fd = bo->ion_fd;
  alloc_buffer_info->stride = bo->stride;
  alloc_buffer_info->aligned_width = bo->aligned_width;
  alloc_buffer_info->aligned_height = bo->aligned_height;
  alloc_buffer_info->format = buffer_config.format;
  alloc_buffer_info->size = bo->size;
  alloc_buffer_info->id = bo->ion_fd;
  alloc_buffer_info->usage = alloc_flags;

  return 0;
}

int DisplayHalBufferAllocator::FreeBuffer(BufferInfo *buffer_info) {
  struct gbm_bo *bo = static_cast<struct gbm_bo *>(buffer_info->private_data);
  gbm_bo_destroy(bo);
  AllocatedBufferInfo &alloc_buffer_info = buffer_info->alloc_buffer_info;
  alloc_buffer_info.fd = -1;
  alloc_buffer_info.stride = 0;
  alloc_buffer_info.size = 0;
  buffer_info->private_data = NULL;

  return 0;
}

uint32_t DisplayHalBufferAllocator::GetBufferSize(BufferInfo *buffer_info) {
  return 0;
}

int DisplayHalBufferAllocator::GetAllocatedBufferInfo(const BufferConfig &buffer_config,
                                                      AllocatedBufferInfo *allocated_buffer_info) {
  return 0;
}

int DisplayHalBufferAllocator::GetBufferLayout(const AllocatedBufferInfo &buf_info,
                                                  uint32_t stride[4], uint32_t offset[4],
                                                  uint32_t *num_planes) {
  CHECK_GBM_INTF_INST();
  struct gbm_bo *bo;
  struct gbm_import_fd_data import_fd_data;
  uint32_t format = GBM_FORMAT_ARGB8888;
  uint64_t flags = 0;
  uint32_t ubwc_status = 0;
  generic_buf_layout_t buf_layout;

  SetBufferInfo(buf_info.format, &format, &flags);

  // TODO(avdheshs): Need to remove dup
  import_fd_data.fd = dup(buf_info.fd);
  import_fd_data.format = format;
  import_fd_data.width = buf_info.aligned_width;
  import_fd_data.height = buf_info.aligned_height;

  // Import gbm bo from buf_info
  bo = gbm_bo_import(gbm_, GBM_BO_IMPORT_FD, &import_fd_data, buf_info.usage);

  if (bo == NULL) {
      DLOGE("GBM bo NULL");
      return kErrorNone;
  }

  format = gbm_bo_get_format(bo);

  if (IsFormatVideo(format) == false) {
    stride[0] = gbm_bo_get_stride(bo);
    offset[0] = 0;
    *num_planes = 1;
    gbm_bo_destroy(bo);
    return kErrorNone;
  }

  // TODO(rkyatham): recheck below part
  uint32_t height = gbm_bo_get_height(bo);
  if (format == GBM_FORMAT_NV12) {
    *num_planes = 2;  // for NV12 format
  }

  gbm_perform(GBM_PERFORM_GET_PLANE_INFO, bo, &buf_layout);
  gbm_perform(GBM_PERFORM_GET_UBWC_STATUS, bo, &ubwc_status);

  if (IsVideoFormatLinear(format, ubwc_status)) {
    stride[0] = buf_layout.planes[0].v_increment;
    offset[0] = 0;

    stride[1] = stride[0];
    offset[1] = stride[0]*height;
  }

  if (IsVideoFormatUBWC(format, ubwc_status)) {
    stride[0] = buf_layout.planes[0].v_increment;
    stride[1] = buf_layout.planes[1].v_increment;
    offset[0] = 0;
    offset[1] = 0;
  }

  gbm_bo_destroy(bo);

  return kErrorNone;
}

bool DisplayHalBufferAllocator::IsVideoFormatLinear(uint32_t fmt, uint32_t ubwc_status) {
  bool is_videofmt_linear = false;

  if (!ubwc_status) {
    switch (fmt) {
    case GBM_FORMAT_NV12:
    case GBM_FORMAT_P010:
      is_videofmt_linear = true;
      break;
    default:
      DLOGW("Unsupported format 0x%x\n", fmt);
      is_videofmt_linear = false;
      break;
    }
  }

  return is_videofmt_linear;
}

bool DisplayHalBufferAllocator::IsVideoFormatUBWC(uint32_t fmt, uint32_t ubwc_status) {
  bool is_videofmt_ubwc = false;

  if (ubwc_status) {
    switch (fmt) {
    case GBM_FORMAT_NV12:
    case GBM_FORMAT_YCbCr_420_TP10_UBWC:
      is_videofmt_ubwc = true;
      break;
    default:
      DLOGW("Unsupported format 0x%x\n", fmt);
      is_videofmt_ubwc = false;
      break;
    }
  }

  return is_videofmt_ubwc;
}

bool DisplayHalBufferAllocator::IsFormatVideo(uint32_t fmt) {
  bool is_video_present = false;

  switch (fmt) {
    case GBM_FORMAT_NV12:
    case GBM_FORMAT_YCbCr_420_TP10_UBWC:
    case GBM_FORMAT_P010:
      is_video_present = true;
      break;
    default:
      is_video_present = false;
      break;
  }

  return is_video_present;
}

int DisplayHalBufferAllocator::SetBufferInfo(LayerBufferFormat format, uint32_t *target,
                                                uint64_t *flags) {
  switch (format) {
    case kFormatRGBA8888:                 *target = GBM_FORMAT_ABGR8888;             break;
    case kFormatRGBX8888:                 *target = GBM_FORMAT_XBGR8888;             break;
    case kFormatRGB888:                   *target = GBM_FORMAT_BGR888;               break;
    case kFormatBGR888:                   *target = GBM_FORMAT_RGB888;               break;
    case kFormatRGB565:                   *target = GBM_FORMAT_BGR565;               break;
    case kFormatBGR565:                   *target = GBM_FORMAT_RGB565;               break;
    case kFormatBGRA8888:                 *target = GBM_FORMAT_ARGB8888;             break;
    case kFormatBGRX8888:                 *target = GBM_FORMAT_XRGB8888;             break;
    case kFormatYCbCr420SemiPlanarVenus:  *target = GBM_FORMAT_NV12;                 break;
    case kFormatYCbCr420SPVenusUbwc:      *target = GBM_FORMAT_NV12;
                                          *flags = GBM_BO_USAGE_UBWC_ALIGNED_QTI;
                                          break;
    case kFormatRGBA8888Ubwc:             *target = GBM_FORMAT_ABGR8888;
                                          *flags = GBM_BO_USAGE_UBWC_ALIGNED_QTI |
                                                   GBM_BO_USAGE_HW_RENDERING_QTI;
                                          break;
    case kFormatRGBX8888Ubwc:             *target = GBM_FORMAT_XBGR8888;
                                          *flags = GBM_BO_USAGE_UBWC_ALIGNED_QTI |
                                                 GBM_BO_USAGE_HW_RENDERING_QTI;
                                          break;
    case kFormatBGR565Ubwc:               *target = GBM_FORMAT_RGB565;
                                          *flags = GBM_BO_USAGE_UBWC_ALIGNED_QTI |
                                                   GBM_BO_USAGE_HW_RENDERING_QTI;
                                          break;
    case kFormatABGR2101010:              *target = GBM_FORMAT_ABGR2101010;          break;
    case kFormatRGBA1010102:              *target = GBM_FORMAT_ABGR2101010;          break;
    case kFormatRGBA1010102Ubwc:          *target = GBM_FORMAT_ABGR2101010;
                                          *flags = GBM_BO_USAGE_UBWC_ALIGNED_QTI |
                                                   GBM_BO_USAGE_HW_RENDERING_QTI;
                                          break;
    case kFormatYCbCr420TP10Ubwc:         *target = GBM_FORMAT_YCbCr_420_TP10_UBWC;  break;
    case kFormatYCbCr420P010Ubwc:         *target = GBM_FORMAT_YCbCr_420_P010_UBWC;  break;
    case kFormatYCbCr420P010:             *target = GBM_FORMAT_P010;                 break;
    case kFormatC8UbwcFsc:                *target = GBM_FORMAT_C8;                   break;
    case kFormatC8Fsc:                    *target = GBM_FORMAT_C8_LINEAR;            break;
                                          *flags = GBM_BO_USE_RENDERING;
    default:
      DLOGE("Unsupported format = 0x%x", format);
      return -1;
    }

  return 0;
}

}  // namespace sdm
