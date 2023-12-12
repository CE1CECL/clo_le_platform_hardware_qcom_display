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

// The following values matches the HEVC spec
typedef enum ColorPrimaries {
  // Unused = 0;
  ColorPrimaries_BT709_5     = 1,  // ITU-R BT.709-5 or equivalent
  /* Unspecified = 2, Reserved = 3*/
  ColorPrimaries_BT470_6M    = 4,  // ITU-R BT.470-6 System M or equivalent
  ColorPrimaries_BT601_6_625 = 5,  // ITU-R BT.601-6 625 or equivalent
  ColorPrimaries_BT601_6_525 = 6,  // ITU-R BT.601-6 525 or equivalent
  ColorPrimaries_SMPTE_240M  = 7,  // SMPTE_240M
  ColorPrimaries_GenericFilm = 8,  // Generic Film
  ColorPrimaries_BT2020      = 9,  // ITU-R BT.2020 or equivalent
  ColorPrimaries_SMPTE_ST428 = 10,  // SMPTE_240M
  ColorPrimaries_AdobeRGB    = 11,
  ColorPrimaries_DCIP3       = 12,
  ColorPrimaries_EBU3213     = 22,
  ColorPrimaries_Max         = 0xff,
} ColorPrimaries;

typedef enum GammaTransfer {
  // Unused = 0;
  Transfer_sRGB            = 1,  // ITR-BT.709-5
  /* Unspecified = 2, Reserved = 3 */
  Transfer_Gamma2_2        = 4,
  Transfer_Gamma2_8        = 5,
  Transfer_SMPTE_170M      = 6,  // BT.601-6 525 or 625
  Transfer_SMPTE_240M      = 7,  // SMPTE_240M
  Transfer_Linear          = 8,
  Transfer_Log             = 9,
  Transfer_Log_Sqrt        = 10,
  Transfer_XvYCC           = 11,  // IEC 61966-2-4
  Transfer_BT1361          = 12,  // Rec.ITU-R BT.1361 extended gamut
  Transfer_sYCC            = 13,  // IEC 61966-2-1 sRGB or sYCC
  Transfer_BT2020_2_1      = 14,  // Rec. ITU-R BT.2020-2 (same as the values 1, 6, and 15)
  Transfer_BT2020_2_2      = 15,  // Rec. ITU-R BT.2020-2 (same as the values 1, 6, and 14)
  Transfer_SMPTE_ST2084    = 16,  // 2084
  Transfer_ST_428          = 17,  // SMPTE ST 428-1
  Transfer_HLG             = 18,  // ARIB STD-B67
  Transfer_Max             = 0xff,
} GammaTransfer;

enum RenderIntent {
  //<! Colors with vendor defined gamut
  kRenderIntentNative,
  //<! Colors with in gamut are left untouched, out side the gamut are hard clipped
  kRenderIntentColorimetric,
  //<! Colors with in gamut are ehanced, out side the gamuat are hard clipped
  kRenderIntentEnhance,
  //<! Tone map hdr colors to display's dynamic range, mapping to display gamut is
  //<! defined in colormertic.
  kRenderIntentToneMapColorimetric,
  //<! Tone map hdr colors to display's dynamic range, mapping to display gamut is
  //<! defined in enhance.
  kRenderIntentToneMapEnhance,
  //<! Custom render intents range
  kRenderIntentOemCustomStart = 0x100,
  kRenderIntentOemCustomEnd = 0x1ff,
  //<! If STC implementation returns kOemModulateHw render intent, STC manager will
  //<! call the implementation for all the render intent/blend space combination.
  //<! STC implementation can modify/modulate the HW assets.
  kRenderIntentOemModulateHw = 0xffff - 1,
  kRenderIntentMaxRenderIntent = 0xffff
};

struct IlluminationParams {
  EyeIndex eye_index;
  uint32_t r_value;
  uint32_t g_value;
  uint32_t b_value;
};

struct IlluminationInfo {
  IlluminationParams left_eye;
  IlluminationParams right_eye;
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
  uint32_t num_fsc_fields = 0;
  uint32_t fps = 0;
  uint32_t illumination_min = 0;
  uint32_t illumination_max = 1023;
};

struct ColorMode {
  //<! Blend-Space gamut
  ColorPrimaries gamut = ColorPrimaries_Max;
  //<! Blend-space Gamma
  GammaTransfer gamma = Transfer_Max;
  //<! Intent of the mode
  RenderIntent intent = kRenderIntentMaxRenderIntent ;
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

  /*! @brief Method to set color mode with render intent
    @param[in] mode - contains blend space and render intent info
    @return Returns 0 on success otherwise errno
  */
  virtual int SetColorModeWithRenderIntent(struct ColorMode mode) = 0;

  /*! @brief Method to get all the supported color modes
    @param[out] out_num_modes - specifies the number of color modes
    @param[out] out_modes - pointer which contains all color modes that
                            are parsed from json files
    @return Returns 0 on success otherwise errno
  */
  virtual int GetColorModes(uint32_t *out_num_modes, struct ColorMode *out_modes) = 0;
  // Gets Panel Illumination
  virtual int GetIllumination(IlluminationInfo *config) = 0;
};

};  // namespace sdm
#endif  // __COMPOSER_DISPLAY_INTF_H__
