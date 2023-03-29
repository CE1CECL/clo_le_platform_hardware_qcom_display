/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_DISPLAY_INTF_H__
#define __COMPOSER_DISPLAY_INTF_H__

#include <vector>
namespace sdm {

enum EyeIndex {
  kEyeLeft = 0,
  kEyeRight,
};

enum PowerMode {
  kPowerOff,
  kPowerOn,
};

enum BufferFormat {
  kRGBA8888,
  kRGBA8888Ubwc,
  kC8,
  kC8Ubwc,
  kInvalid,
};

struct IlluminationParams {
  EyeIndex eye_index;
  uint32_t r_value;
  uint32_t g_value;
  uint32_t b_value;
};

struct BufferPlane {
  int32_t fd = -1;
  uint32_t offset = 0;
  uint32_t stride = 0;
};

struct ComposerBuffer {
  bool secure = false;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t unaligned_width = 0;
  uint32_t unaligned_height = 0;
  uint32_t size = 0;
  int32_t acquire_fence_fd = -1;
  int32_t release_fence_fd = -1;
  uint64_t handle_id = 0;
  uint64_t usage = 0;
  BufferFormat format = kRGBA8888;
  BufferPlane planes[5] = {};
};

struct DisplayInfo {
  bool fsc_panel = false;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t format = 0;
  uint32_t num_fsc_fields = 0;
  uint32_t fps = 0;
  uint32_t illumination_min = 0;
  uint32_t illumination_max = 1023;
};

class DisplayComposer {
 public:
  // Provides singleton Composer Instance
  static DisplayComposer *GetInstance();
  // Releases the singleton Composer Instance
  static int ReleaseInstance();
  // Initialise FrameCapture
  virtual int Start() = 0;
  // DeInitialise FrameCapture
  virtual int Stop() = 0;
  // Show the contents to the display
  virtual int ShowContent(const std::vector<ComposerBuffer> &buffers) = 0;
  // Clear the layerstack
  virtual int Clear() = 0;
  // Set Panel Illumination
  virtual int SetIllumination(const IlluminationParams &config) = 0;
  // Sets display power modes
  virtual int SetPowerMode(const PowerMode &mode) = 0;
  // Gets display capabilities
  virtual int GetDisplayInfo(DisplayInfo *displayInfo) = 0;
};

};  // namespace sdm
#endif  // __COMPOSER_DISPLAY_INTF_H__
