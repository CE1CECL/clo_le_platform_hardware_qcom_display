/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include <utils/rect.h>
#include <vector>

#include "composer_display_impl.h"

#undef LOG_TAG
#define LOG_TAG "DisplayComposerImpl"
#define __CLASS__ "DisplayComposerImpl"

namespace sdm {

#define CHECK_CORE_INTF_INST()      if (core_intf_ == nullptr) { \
                                        DLOGE("ERROR: core_intf_ instance doesn't exist");\
                                        return -1; \
                                    }

#define CHECK_DISP_INTF_INST()      if (display_intf_ == nullptr) { \
                                        DLOGE("ERROR: display_intf_ instance doesn't exist");\
                                        return -1; \
                                    }

DisplayComposerImpl * DisplayComposerImpl::display_hal_ = nullptr;

DisplayComposerImpl * DisplayComposerImpl::GetInstance() {
  if (display_hal_ != nullptr) {
    DLOGI("Singleton display enabled, reclaiming the existing handle!!");
    return display_hal_;
  }

  display_hal_ = new DisplayComposerImpl();
  if (display_hal_ == nullptr) {
    return display_hal_;
  }

  int ret = display_hal_->DisplayInit();
  if (ret != 0) {
    DLOGE("display Init failed");
    delete display_hal_;
    display_hal_ = nullptr;
  }

  return display_hal_;
}

int DisplayComposerImpl::ReleaseInstance() {
  display_hal_->DisplayDeInit();
  delete display_hal_;
  display_hal_ = nullptr;

  return 0;
}

int DisplayComposerImpl::DisplayInit() {
  LOG_ENTRY();
  DisplayError error = kErrorNone;

  error = CoreInterface::CreateCore(this, this, nullptr, nullptr, &core_intf_);
  if (error != kErrorNone) {
    DLOGE("create CoreInterface failed. Error = %d core_intf_ = %p", error, core_intf_);
    return -1;
  }

  CHECK_CORE_INTF_INST();
  error = core_intf_->CreateDisplay(kPrimary, this, &display_intf_);
  if (error != kErrorNone) {
    DLOGE("Display creation failed. Error = %d display_intf_ = %p", error, display_intf_);
    CoreInterface::DestroyCore();
    core_intf_ = nullptr;
    return -1;
  }

  // SetDrawMethod to enable commitOrPrepare.
  error = display_intf_->SetDrawMethod(kDrawUnified);
  if (error != kErrorNone) {
    DLOGE("Failed to set draw method");
  }

  error = display_intf_->GetStcColorModes(&stc_mode_list_);
  if (error != kErrorNone) {
    DLOGW("Failed to get Stc color modes, error %d", error);
    stc_mode_list_.list.clear();
  } else {
    DLOGI("Stc mode count %d", stc_mode_list_.list.size());
  }

  PopulateColorModes();

  dbus_handler_ = new DisplayDbusHandler(display_intf_, this, this);
  if (!dbus_handler_) {
    DisplayDeInit();
    return -1;
  }

  GetDisplayInfo(&display_info_);
  capabilies_loaded_ = true;

  LOG_EXIT();
  return 0;
}

void DisplayComposerImpl::HandleRefresh() {
  while (1) {
    {
      std::unique_lock<std::mutex> lock(refresh_lock_);
      while (!pending_refresh_) {
        cv_.wait(lock);
      }
    }

    {
      std::unique_lock<std::mutex> lock(disp_hal_mtx_);
      while (!valid_layer_stack_) {
        cv_valid_stack_.wait(lock);
      }

      clock_t begin_time = clock();
      int error = kErrorNone;
      layer_stack_ = prev_layer_stack_;
      // Clear geometry changed flag.
      layer_stack_.flags.geometry_changed = false;
      layer_stack_.needs_validate = false;
      for (auto &layer : layer_stack_.layers) {
        layer->geometry_changes = GeometryChanges::kNone;
      }

      error = ApplyCurrentColorModeWithRenderIntent();
      if (error) {
        DLOGW("Failed to ApplyCurrentColorModeWithRenderIntent. Error = %d", error);
      }
      error = display_intf_->CommitOrPrepare(&layer_stack_);
      if (error == kErrorNeedsCommit) {
        DLOGW("Fall back to 2 pass approach");
        error = display_intf_->Commit(&layer_stack_);
        if (error != kErrorNone) {
          DLOGE("Commit failed with error %d", error);
          continue;
        }
      }

      DLOGV("Refresh end took %f", ((clock() - begin_time) / 1000.f));
    }
    {
      std::unique_lock<std::mutex> lock(refresh_lock_);
      pending_refresh_--;
    }
  }
}

void DisplayComposerImpl::NotifyCwbDone(int32_t status, const LayerBuffer& buffer) {
  dbus_handler_->NotifyCwbDone(status, buffer);
}

int DisplayComposerImpl::SetPowerMode(const PowerMode &mode) {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  CHECK_DISP_INTF_INST();

  DisplayState disp_state = (mode == kPowerOff) ? kStateOff : kStateOn;

  shared_ptr<Fence> release_fence = nullptr;
  DisplayError error = display_intf_->SetDisplayState(disp_state, true, &release_fence);
  if (error != kErrorNone) {
    DLOGE("SetDisplay state %s failed. Error = %d", (disp_state == kStateOn) ? "On" : "Off", error);
    return -1;
  }

  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::Stop() {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  CHECK_DISP_INTF_INST();

  {
    // Reseting pending refresh to zero
    std::unique_lock<std::mutex> lock(refresh_lock_);
    pending_refresh_ = 0;
  }

  if (dbus_handler_->DeInit() != 0) {
    return -1;
  }

  DisplayError error = kErrorNone;
  error = display_intf_->Flush(&layer_stack_);
  if (error != kErrorNone) {
      DLOGE("Flush failed. Error");
      return -1;
  }

  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::Clear() {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  ClearLayerStack();
  LOG_EXIT();
  return 0;
}

void DisplayComposerImpl::ClearLayerStack() {
  for (auto layer : layer_stack_.layers) {
    delete layer;
  }

  valid_layer_stack_ = false;
  prev_layer_stack_ = {};
  layer_stack_ = {};
  cv_valid_stack_.notify_all();
}

void DisplayComposerImpl::GetLayerBuffer(const ComposerBuffer &buffer, LayerBuffer *input_buffer) {
  input_buffer->width = buffer.width;
  input_buffer->height = buffer.height;
  input_buffer->unaligned_width = buffer.unaligned_width;
  input_buffer->unaligned_height = buffer.unaligned_height;
  input_buffer->size = buffer.size;
  input_buffer->format = GetSDMFormat(buffer.format);

  for (int field_buffer = 0; field_buffer < display_info_.num_fsc_fields; field_buffer++) {
    input_buffer->planes[field_buffer].fd = buffer.planes[field_buffer].fd;
    input_buffer->planes[field_buffer].offset = buffer.planes[field_buffer].offset;
    input_buffer->planes[field_buffer].stride = buffer.planes[field_buffer].stride;
    input_buffer->planes[field_buffer].field =  static_cast<FSCBufferField>(field_buffer);
  }

  input_buffer->flags.secure = buffer.secure;
  input_buffer->handle_id = buffer.handle_id;
  input_buffer->usage =  buffer.usage;
}

int DisplayComposerImpl::BuildLayerStack(const std::vector<ComposerBuffer> &buffers) {
  if (buffers.size() != 2) {
    DLOGE("Invalid no of buffers");
    return -1;
  }
  layer_stack_ = LayerStack();
  layer_stack_.flags.geometry_changed = 1U;
  layer_stack_.needs_validate = true;
  layer_stack_.flags.system_cache = true;

  shared_ptr<Fence> r_field_fence = Fence::Create(buffers[0].acquire_fence_fd, "R_field_fence");
  for (int i = 0; i < buffers.size(); i++) {
    Layer *layer = new Layer();

    layer->flags = {};
    layer->flags.updating = true;
    if (!layer_stack_.flags.secure_present && buffers[i].secure) {
      layer_stack_.flags.secure_present = true;
    }

    GetLayerBuffer(buffers[i], &layer->input_buffer);
    layer->input_buffer.acquire_fence = r_field_fence;
    layer->input_buffer.flags.video = IsVideo(layer->input_buffer.format);

    // FSC to RGB expects blending as opaque, alpha & bg_alpha as 255.
    layer->blending = kBlendingOpaque;
    layer->plane_alpha = 0xff;
    layer->plane_bg_alpha = 0xff;

    layer->src_rect.left = 0;
    layer->src_rect.top = 0;
    layer->src_rect.right = buffers[i].unaligned_width;
    layer->src_rect.bottom = buffers[i].unaligned_height;

    layer->dst_rect.left = i * display_info_.width;
    layer->dst_rect.top = 0;
    layer->dst_rect.right = (i + 1) * display_info_.width;
    layer->dst_rect.bottom = display_info_.height;

    layer_stack_.layers.push_back(layer);
  }

  return 0;
}

int DisplayComposerImpl::ValidateAndPresent() {
  DisplayError error = display_intf_->Prepare(&layer_stack_);
  if (error != kErrorNone) {
    DLOGE("Prepare failed. Error = %d", error);
    return -1;
  }

  error = display_intf_->Commit(&layer_stack_);
  if (error != kErrorNone) {
    DLOGE("Commit failed. Error = %d", error);
    return -1;
  }
  prev_layer_stack_ = layer_stack_;

  return 0;
}

int DisplayComposerImpl::ShowContent(const std::vector<ComposerBuffer> &buffers) {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  CHECK_DISP_INTF_INST();

  if (esd_reset_panel_) {
    return -1;
  }

  BuildLayerStack(buffers);

  if (ValidateAndPresent() != 0) {
    return -1;
  }

  dbus_handler_->SetFCMSessionType(layer_stack_.flags.secure_present);

  valid_layer_stack_ = true;
  cv_valid_stack_.notify_all();

  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::AddSolidFillToLayerStack(const uint32_t &eye_index, const uint32_t &color,
                                                  LayerRect src_roi) {
  LayerRect eye_rect = {0, 0, static_cast<float>(display_info_.width),
                        static_cast<float>(display_info_.height)};
  if (src_roi == LayerRect{0, 0, 0, 0}) {
    src_roi = eye_rect;
  }
  // Validate and update solidfill roi based on Panel
  LayerRect dst_roi;
  int ret = UpdateSolidFillROI(eye_index, src_roi, &dst_roi);
  if (ret != 0) {
    return ret;
  }

  Layer *layer = new Layer();

  layer_stack_.flags.geometry_changed = 1U;
  layer_stack_.needs_validate = true;
  layer->flags = {};
  layer->flags.updating = true;
  layer->flags.solid_fill = 1;
  layer->solid_fill_color = color;
  layer->blending = kBlendingOpaque;
  layer->plane_alpha = 0xff;

  layer->src_rect = src_roi;
  layer->dst_rect = dst_roi;

  layer_stack_.layers.push_back(layer);

  return 0;
}

int DisplayComposerImpl::UpdateSolidFillROI(const uint32_t &eye_index, const LayerRect &in_roi,
                                            LayerRect *out_roi) {
  LayerRect eye_rect = {0, 0, static_cast<float>(display_info_.width),
                        static_cast<float>(display_info_.height)};
  if (!(IsValid(in_roi) && Contains(eye_rect, in_roi))) {
    DLOGE("Invalid solidfill ROI [l t r b] : [%f %f %f %f]", in_roi.left, in_roi.top,
                                                             in_roi.right, in_roi.bottom);
    return -1;
  }

  uint32_t eye_width = display_info_.width;
  uint32_t eye_height = display_info_.height;
  if (display_info_.fsc_panel) {
    if ((INT(in_roi.left) % display_info_.num_fsc_fields != 0) ||
        (INT(in_roi.right) % display_info_.num_fsc_fields != 0)) {
      DLOGE("ROI left and right should be multiple of %d", display_info_.num_fsc_fields);
      return -1;
    }

    *out_roi = in_roi;
  }

  if (eye_index == kEyeRight) {
    out_roi->left += eye_width;
    out_roi->right += eye_width;
  }
  DLOGI("solid Fill out ROI [l t r b] : [%f %f %f %f]", out_roi->left, out_roi->top,
                                                        out_roi->right, out_roi->bottom);

  return 0;
}

int DisplayComposerImpl::ProgramSolidFillContent(const uint32_t &eye_index, const uint32_t &color,
                                                 const LayerRect &solidfill_roi) {
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  if (!display_info_.fsc_panel) {
    DLOGE("Solid Fill Feature not supported");
    return -1;
  }

  if (!valid_layer_stack_) {
    DLOGE("Layerstack is not valid");
    return -1;
  }

  for (auto layer : layer_stack_.layers) {
    if (layer->flags.solid_fill) {
      DLOGE("SolidFill layer already present");
      return -1;
    }
  }

  int ret = AddSolidFillToLayerStack(eye_index, color, solidfill_roi);
  if (ret != 0) {
    return ret;
  }

  ret = ValidateAndPresent();

  return ret;
}

int DisplayComposerImpl::RemoveSolidFillContent() {
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  if (!display_info_.fsc_panel) {
    DLOGE("Solid Fill Feature not supported");
    return -1;
  }

  if (!valid_layer_stack_) {
    DLOGE("Layerstack is not valid");
    return -1;
  }

  bool solidfill_present = false;
  for (auto it = layer_stack_.layers.begin(); it != layer_stack_.layers.end();) {
    if ((*it)->flags.solid_fill != 1) {
      it++;
      continue;
    }
    solidfill_present = true;
    delete *it;
    it = layer_stack_.layers.erase(it);
  }

  if (!solidfill_present) {
    DLOGE("SolidFill layer are not found");
    return -1;
  }

  int ret = ValidateAndPresent();
  if (ret != 0) {
    return ret;
  }

  return 0;
}

LayerBufferFormat DisplayComposerImpl::GetSDMFormat(BufferFormat comp_format) {
  switch (comp_format) {
    case kRGBA8888:         return kFormatRGBA8888;
    case kRGBA8888Ubwc:     return kFormatRGBA8888Ubwc;
    case kC8Ubwc:           return kFormatC8UbwcFsc;
    case kC8:               return kFormatC8Fsc;
    default:
      DLOGE("Unsupported format type");
      return kFormatInvalid;
  }
  return kFormatInvalid;
}

bool DisplayComposerImpl::IsVideo(const LayerBufferFormat& format) {
  if (format < kFormatYCbCr420Planar) {
    return false;
  }

  return true;
}


int DisplayComposerImpl::GetDisplayInfo(DisplayInfo *displayInfo) {
  LOG_ENTRY();
  if (capabilies_loaded_) {
    *displayInfo = display_info_;
    return 0;
  }

  CHECK_DISP_INTF_INST();
  DisplayConfigVariableInfo display_config;
  uint32_t active_index = 0;
  DisplayError error = kErrorNone;

  error = display_intf_->GetActiveConfig(&active_index);
  if (error != kErrorNone) {
    DLOGE("GetActiveConfig failed. Error = %d", error);
    return -1;
  }

  error = display_intf_->GetConfig(active_index, &display_config);
  if (error != kErrorNone) {
    DLOGE("GetConfig failed. Error = %d", error);
    return -1;
  }

  displayInfo->width = display_config.fsc_panel ?
                       (display_config.x_pixels * display_config.num_fsc_fields) / 2 :
                       display_config.x_pixels / 2;
  displayInfo->height = display_config.fsc_panel ?
                        display_config.y_pixels / display_config.num_fsc_fields :
                        display_config.y_pixels;
  displayInfo->fsc_panel = display_config.fsc_panel;
  displayInfo->num_fsc_fields = display_config.num_fsc_fields;
  displayInfo->fps = display_config.fps;

  LOG_EXIT();
  return 0;
}

DisplayError DisplayComposerImpl::HandleEvent(DisplayEvent event) {
  switch (event) {
    case kPanelDeadEvent:
      HandlePanelDead();
      break;
    default:
      DLOGW("Unknown event: %d", event);
      break;
  }

  return kErrorNone;
}

DisplayError DisplayComposerImpl::Refresh() {
  std::unique_lock<std::mutex> lock(refresh_lock_);
  pending_refresh_++;
  cv_.notify_all();

  return kErrorNone;
}

void DisplayComposerImpl::HandlePanelDead() {
  sdm::DisplayType display_type;
  DisplayError error = kErrorNone;
  error = display_intf_->GetDisplayType(&display_type);
  if (error != kErrorNone) {
    DLOGE("Failed to get last display type with error %d", error);
    return;
  }

  if (display_type != kPrimary) {
    DLOGE("Current display is not primary");
    return;
  }

  esd_reset_panel_ = true;
  shared_ptr<Fence> release_fence;

  DisplayState last_display_state = {};
  error = display_intf_->GetDisplayState(&last_display_state);
  if (error != kErrorNone) {
    DLOGE("Failed to get last display state with error %d", error);
    return;
  }

  error = display_intf_->SetDisplayState(kStateOff, true, &release_fence);
  if (error != kErrorNone) {
    DLOGE("Failed to power off the display with error %d", error);
    return;
  }

  error = display_intf_->SetDisplayState(last_display_state, false, &release_fence);
  if (error != kErrorNone) {
    DLOGE("Failed to SetDisplayState with error %d", error);
    return;
  }

  Refresh();
  esd_reset_panel_ = false;
}

int DisplayComposerImpl::SetIllumination(const IlluminationParams &config) {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  CHECK_DISP_INTF_INST();

  IlluminationConfig data = {config.r_value, config.g_value, config.b_value};
  DisplayError error = display_intf_->SetIllumination(config.eye_index, data);
  if (error != kErrorNone) {
    DLOGE("SetIllumination failed. Error = %d", error);
    return -1;
  }

  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::GetIllumination(IlluminationInfo *config) {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  CHECK_DISP_INTF_INST();

  IlluminationConfig left_eye, right_eye;
  DisplayError error = display_intf_->GetIllumination(kEyeLeft, &left_eye);
  if (error != kErrorNone) {
    DLOGE("GetIllumination failed for left eye. Error = %d", error);
    return -1;
  }
  config->left_eye.eye_index = kEyeLeft;
  config->left_eye.r_value = left_eye.r_value;
  config->left_eye.g_value = left_eye.g_value;
  config->left_eye.b_value = left_eye.b_value;

  error = display_intf_->GetIllumination(kEyeRight, &right_eye);
  if (error != kErrorNone) {
    DLOGE("GetIllumination failed for right eye. Error = %d", error);
    return -1;
  }
  config->right_eye.eye_index = kEyeRight;
  config->right_eye.r_value = right_eye.r_value;
  config->right_eye.g_value = right_eye.g_value;
  config->right_eye.b_value = right_eye.b_value;

  DLOGI_IF(kTagDisplay,"DisplayIllumnation: Eye:%d Illumination [R G B]:[%d %d %d] "
           "Eye:%d Illumination [R G B]:[%d %d %d]",config->left_eye.eye_index,
           config->left_eye.r_value, config->left_eye.g_value, config->left_eye.b_value,
           config->right_eye.eye_index, config->right_eye.r_value,config->right_eye.g_value,
           config->right_eye.b_value);

  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::DisplayDeInit() {
  LOG_ENTRY();
  CHECK_DISP_INTF_INST();
  CHECK_CORE_INTF_INST();

  DisplayError error = core_intf_->DestroyDisplay(display_intf_);
  if (error != kErrorNone) {
    DLOGE("Display destroy failed. Error = %d", error);
    return -1;
  }
  display_intf_ = nullptr;

  error = CoreInterface::DestroyCore();
  if (error != kErrorNone) {
    DLOGE("Display core de-initialization failed. Error = %d", error);
    return -1;
  }
  core_intf_ = nullptr;

  delete dbus_handler_;
  dbus_handler_ = nullptr;

  DLOGD("Display destroy successful");
  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::Start() {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);

  CHECK_DISP_INTF_INST();
  if (dbus_handler_->Init() != 0) {
    return -1;
  }

  // Async task to handle refresh calls
  if (!refresh_future_.valid()) {
    // In multisession usecase start async thread only once
    refresh_future_ = std::async(std::launch::async, [&](){
                                HandleRefresh();
                                });
  }

  LOG_EXIT();
  return 0;
}

void DisplayComposerImpl::PopulateColorModes() {
  for (uint32_t i = 0; i < stc_mode_list_.list.size(); i++) {
    snapdragoncolor::ColorMode stc_mode = stc_mode_list_.list[i];
    ColorPrimaries gamut = static_cast<ColorPrimaries>(stc_mode.gamut);
    GammaTransfer gamma = static_cast<GammaTransfer>(stc_mode.gamma);
    RenderIntent intent = static_cast<RenderIntent>(stc_mode.intent);
    color_mode_map_[gamut][gamma][intent] = stc_mode;
  }
}

int DisplayComposerImpl::SetColorModeWithRenderIntent(struct ColorMode mode) {
  LOG_ENTRY();
  std::lock_guard<std::mutex> lock(disp_hal_mtx_);
  if (mode.gamut < ColorPrimaries_BT709_5 || mode.gamut >= ColorPrimaries_Max) {
    DLOGE("Invalid color primaries %d", mode.gamut);
    return -EINVAL;
  }

  if (mode.gamma < Transfer_sRGB || mode.gamma >= Transfer_Max) {
    DLOGE("Invalid gamma transfer %d", mode.gamma);
    return -EINVAL;
  }

  if (mode.intent >= kRenderIntentMaxRenderIntent ) {
    DLOGE("Invalid intent  %d", mode.intent);
    return -EINVAL;
  }

  if (current_mode_.gamut == mode.gamut && current_mode_.gamma == mode.gamma &&
      current_mode_.intent == mode.intent) {
    return 0;
  }

  current_mode_ = mode;
  apply_mode_ = true;
  Refresh();
  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::GetColorModes(uint32_t *out_num_modes, struct ColorMode *out_modes) {
  LOG_ENTRY();
  if (!out_num_modes || !out_modes) {
    DLOGE("Invalid parameters");
    return -EINVAL;
  }

  auto it = stc_mode_list_.list.begin();
  *out_num_modes = std::min(*out_num_modes, UINT32(stc_mode_list_.list.size()));
  ColorMode mode = {};
  for (uint32_t i = 0; i < *out_num_modes; it++, i++) {
    mode.gamut = static_cast<ColorPrimaries>(it->gamut);
    mode.gamma = static_cast<GammaTransfer>(it->gamma);
    mode.intent = static_cast<RenderIntent>(it->intent);
    out_modes[i] = mode;
  }
  LOG_EXIT();
  return 0;
}

int DisplayComposerImpl::GetStcColorModeFromMap(const ColorMode &mode,
                                                  snapdragoncolor::ColorMode *out_mode) {
  if (!out_mode) {
    DLOGE("Invalid parameter, out_mode is NULL");
    return -EINVAL;
  }

  if (color_mode_map_.find(mode.gamut) == color_mode_map_.end()) {
    DLOGE("Color Primary %d is not supported", mode.gamut);
    return -ENOTSUP;
  }

  if (color_mode_map_[mode.gamut].find(mode.gamma) == color_mode_map_[mode.gamut].end()) {
    DLOGE("Gamma Transfer %d is not supported", mode.gamma);
    return -ENOTSUP;
  }

  auto iter = color_mode_map_[mode.gamut][mode.gamma].find(mode.intent);
  if (iter != color_mode_map_[mode.gamut][mode.gamma].end()) {
    // Found the mode
    *out_mode = iter->second;
    return 0;
  }

  DLOGW("Can't find color mode gamut %d gamma %d intent %d", mode.gamut, mode.gamma, mode.intent);

  return -ENOTSUP;
}

int DisplayComposerImpl::ApplyCurrentColorModeWithRenderIntent() {
  LOG_ENTRY();
  CHECK_DISP_INTF_INST();

  if (stc_mode_list_.list.size() < 1) {
    return 0;
  }

  if (!apply_mode_) {
    return 0;
  }

  snapdragoncolor::ColorMode mode;
  int ret = GetStcColorModeFromMap(current_mode_, &mode);
  if (ret) {
    DLOGW("Cannot find mode for current_color_mode_ gamut %d gamma %d intent %d ",
           current_mode_.gamut, current_mode_.gamma, current_mode_.intent);
    return 0;
  }

  DLOGI("Applying Stc mode (gamut %d gamma %d intent %d hw_assets.size %d)",
        mode.gamut, mode.gamma, mode.intent, mode.hw_assets.size());
  DisplayError error = display_intf_->SetStcColorMode(mode);
  if (error != kErrorNone) {
    DLOGE("Failed to apply Stc color mode: gamut %d gamma %d intent %d err %d",
        mode.gamut, mode.gamma, mode.intent, error);
    return 0;
  }

  apply_mode_ = false;

  DLOGV_IF(kTagQDCM, "Successfully applied mode gamut = %d, gamma = %d, intent = %d",
           current_mode_.gamut, current_mode_.gamma, current_mode_.intent);
  LOG_EXIT();
  return 0;
}

}  // namespace sdm
