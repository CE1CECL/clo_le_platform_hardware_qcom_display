/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_DISPLAY_IMPL_H__
#define __COMPOSER_DISPLAY_IMPL_H__

#include <frame_capture_intf.h>
#include <core/core_interface.h>
#include <core/sdm_types.h>
#include <core/layer_stack.h>
#include <sstream>
#include <string>
#include <list>
#include <mutex>
#include <future>
#include <vector>
#include <condition_variable>

#include "composer_buffer_allocator.h"
#include "composer_buffer_sync_handler.h"
#include "composer_dbus_handler.h"

#include "composer_display_intf.h"
namespace sdm {

#define LOG_ENTRY()   DLOGV(">> %s", __func__);
#define LOG_EXIT()    DLOGV("<< %s", __func__);

#define MAKE_NO_OP(virtual_method_signature) \
      virtual DisplayError virtual_method_signature { return kErrorNone; }

class DisplayComposerImpl : public DisplayComposer, public DisplayHalBufferAllocator,
                                  public DisplayHalBufferSyncHandler, public DisplayEventHandler {
 public:
  static DisplayComposerImpl *GetInstance();
  static int ReleaseInstance();
  int Start() override;
  int Stop() override;
  int ShowContent(const std::vector<ComposerBuffer> &buffers) override;
  int Clear() override;
  int SetIllumination(const IlluminationParams &config) override;
  int SetPowerMode(const PowerMode &mode) override;
  int GetDisplayInfo(DisplayInfo *displayInfo) override;
  int ProgramSolidFillContent(const uint32_t &eye_index, const uint32_t &color,
                              const LayerRect &solidfill_roi);
  int RemoveSolidFillContent();
  int SetColorModeWithRenderIntent(struct ColorMode mode) override;
  int GetColorModes(uint32_t *out_num_modes, struct ColorMode *out_modes) override;
  int GetIllumination(IlluminationInfo *config) override;
  // DisplayEventHandler virtual functions
  void NotifyCwbDone(int32_t status, const LayerBuffer& buffer);
  MAKE_NO_OP(VSync(const DisplayEventVSync &))
  MAKE_NO_OP(CECMessage(char *))
  MAKE_NO_OP(HistogramEvent(int, uint32_t))
  virtual DisplayError Refresh();
  virtual DisplayError HandleEvent(DisplayEvent event);
  void MMRMEvent(bool restricted) {}
  LayerBufferFormat GetSDMFormat(BufferFormat comp_format);

 private:
  DisplayComposerImpl() {}
  ~DisplayComposerImpl() {}
  int DisplayInit();
  int BuildLayerStack(const std::vector<ComposerBuffer> &buffers);
  void ClearLayerStack();
  int UpdateSolidFillROI(const uint32_t &eye_index, const LayerRect &in_roi, LayerRect *out_roi);
  int AddSolidFillToLayerStack(const uint32_t &eye_index, const uint32_t &color,
                               LayerRect solidfill_roi);
  bool IsVideo(const LayerBufferFormat& format);
  void HandlePanelDead();
  void HandleRefresh();
  int DisplayDeInit();
  void GetLayerBuffer(const ComposerBuffer &buffer, LayerBuffer *input_buffer);
  int ValidateAndPresent();
  void PopulateColorModes();
  int GetStcColorModeFromMap(const ColorMode &mode, snapdragoncolor::ColorMode *out_mode);
  int ApplyCurrentColorModeWithRenderIntent();

  static DisplayComposerImpl *display_hal_;
  CoreInterface *core_intf_ = nullptr;
  DisplayInterface *display_intf_ = nullptr;
  DisplayDbusHandler *dbus_handler_ = nullptr;
  LayerStack layer_stack_;
  DisplayInfo display_info_;
  LayerStack prev_layer_stack_;
  bool esd_reset_panel_ = false;
  bool valid_layer_stack_ = false;

  std::future<void> refresh_future_;
  std::mutex refresh_lock_;
  std::condition_variable cv_;
  uint32_t pending_refresh_ = 0;
  bool capabilies_loaded_ = false;
  std::mutex disp_hal_mtx_;
  std::condition_variable cv_valid_stack_;

  bool apply_mode_ = false;
  ColorMode current_mode_ = {};
  snapdragoncolor::ColorModeList stc_mode_list_ = {};
  typedef std::map<RenderIntent, snapdragoncolor::ColorMode> RenderIntentMap;
  typedef std::map<GammaTransfer, RenderIntentMap> TransferMap;
  std::map<ColorPrimaries, TransferMap> color_mode_map_ = {};
};

};  // namespace sdm

#endif  // __COMPOSER_DISPLAY_IMPL_H__
