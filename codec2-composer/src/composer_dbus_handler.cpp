/*
 * Copyright (c) 2023-2024 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <composer_display_impl.h>
#include <frame_capture_intf.h>
#include <vector>

#include "display_client.h"
#include "composer_dbus_handler.h"

#define __CLASS__ "DisplayDbusHandler"

namespace sdm {

void DisplayDbusHandler::NotifyCwbDone(int32_t status, const LayerBuffer& buffer) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  if (!frame_capture_) {
    DLOGW("NotifyCwbDone after destroy");
    return;
  }

  frame_capture_->NotifyCwbDone(status, buffer);
}

int DisplayDbusHandler::Init() {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  int err = DbusQservice::GetInstance().Connect(this);
  if (err) {
    DLOGE("Failed to connect to DBUS service");
    return -1;
  }

  err = FrameCaptureIntf::Create(display_intf_, buffer_allocator_, sync_handler_, &frame_capture_);
  if (err) {
    DLOGE("Frame capture module creation failed");
    return -1;
  }

  return 0;
}

int DisplayDbusHandler::DeInit() {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  if(frame_capture_) {
    frame_capture_->SetSessionType(kSessionNone);
  }
  // For Multi session should destroy the session to destroy allocated buffer
  // Destroy will ensure the fcm dump of current session
  FrameCaptureIntf::Destroy(frame_capture_);
  frame_capture_ = nullptr;

  return 0;
}

void DisplayDbusHandler::SetFCMSessionType(bool is_secure) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  SessionType type = is_secure ? kSessionSecure : kSessionNonSecure;
  if(frame_capture_) {
    frame_capture_->SetSessionType(type);
  }
}

int DisplayDbusHandler::ParseIlluminationArg(std::vector<char *> input_data, uint32_t *eye_index,
                                             IlluminationConfig *config) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  // packet structure: <eye_index> <illumination value>
  if (input_data.size() != 2) {
    DLOGE("Invalid illumination config input size %d", input_data.size());
    return -1;
  }

  int i = 0;
  *eye_index = atoi(input_data[i++]);
  if (*eye_index < kLeftEye || *eye_index > kRightEye) {
    DLOGE("Invalid Eye Index %d", *eye_index);
    return -1;
  }

  const int max_illumination = 1023;
  int illumination = atoi(input_data[i++]);
  if (illumination < 0 || illumination > max_illumination) {
    DLOGE("Invalid illumination value %d", illumination);
    return -1;
  }

  config->r_value = illumination;
  config->g_value = illumination;
  config->b_value = illumination;

  return 0;
}

int DisplayDbusHandler::HandleIllumination(std::vector<char *> data) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  uint32_t eye_index = 0;
  IlluminationConfig config = {};
  if (ParseIlluminationArg(data, &eye_index, &config)) {
    DLOGE("Invalid arguments!! Failed to Parse");
    return -1;
  }

  DLOGV("Programming illumination for eye %d value [r ,g, b] : [%d, %d, %d]", eye_index,
         config.r_value, config.g_value, config.b_value);
  DisplayError error = display_intf_->SetIllumination(eye_index, config);
  if (error != kErrorNone) {
    DLOGE("SetIllumination failed. Error = %d", error);
    return -1;
  }

  return 0;
}

int DisplayDbusHandler::ParseCWBArg(const std::vector<char *> &input_data, CWBPacketData *pkt) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  CwbConfig &cwb_config = pkt->cwb_config = {};
  CWBEyeIndex &eye_index = pkt->eye_index;
  CWBField &field_index = pkt->field_index;
  int32_t &frame_dump_count = pkt->frame_dump_count = 0;
  bool &stop_cwb = pkt->stop_cwb = false;

  const int32_t min_arg = 2;
  const int32_t max_arg = 7;
  if (input_data.size() == 0) {
    // Stop signal for CWB dump
    stop_cwb = true;
    return 0;
  }

  // check for minimum valid arguments
  if (input_data.size() < min_arg || input_data.size() > max_arg) {
    DLOGE("Invalid no of arguments");
    return -1;
  }

  int i = 0;
  eye_index = static_cast<CWBEyeIndex>(atoi(input_data[i++]));
  if (eye_index < kLeftEye || eye_index > kRightEye) {
    DLOGE("Invalid Eye Index %d", eye_index);
    return -1;
  }

  field_index = static_cast<CWBField>(atoi(input_data[i++]));
  if (field_index < kAllFSCField || eye_index > kBlueFscField) {
    DLOGE("Invalid Field Index %d", field_index);
    return -1;
  }

  cwb_config.tap_point = kDsppTapPoint;
  LayerRect cwb_roi = {};
  // optional param begin
  if (input_data.size() == max_arg - 4) {
    // client specified only num frames
    frame_dump_count = atoi(input_data[i++]);
    if (frame_dump_count <= 0) {
      DLOGE("Invalid frame dump count");
      return -1;
    }
  } else if (input_data.size() == max_arg) {
    // client specified both num frames and CWB ROI
    frame_dump_count = atoi(input_data[i++]);
    if (frame_dump_count <= 0) {
      DLOGE("Invalid frame dump count");
      return -1;
    }
    cwb_roi.left = atoi(input_data[i++]);
    cwb_roi.top = atoi(input_data[i++]);
    cwb_roi.right = atoi(input_data[i++]);
    cwb_roi.bottom = atoi(input_data[i++]);
  } else if (input_data.size() == max_arg - 1) {
    // client specified only CWB ROI
    cwb_roi.left = atoi(input_data[i++]);
    cwb_roi.top = atoi(input_data[i++]);
    cwb_roi.right = atoi(input_data[i++]);
    cwb_roi.bottom = atoi(input_data[i++]);
  }
  cwb_config.cwb_roi = cwb_roi;

  return 0;
}

int DisplayDbusHandler::HandleFrameDump(std::vector<char *> data) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  CWBPacketData pkt;
  int ret = ParseCWBArg(data, &pkt);
  if (ret != 0) {
    return ret;
  }

  if (!frame_capture_) {
    DLOGE("Can not capture frames!! FCM is not created");
    return -1;
  }

  return frame_capture_->ConfigureFCM(pkt);
}

int DisplayDbusHandler::ParseSolidFillArg(const std::vector<char *> &input_data,
                                          uint32_t *eye_index, uint32_t *solidfill_color,
                                          LayerRect *solidfill_roi) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  // packet structure: <eye_index> <red pixel> <green pixel> <blue pixel> <ROI>
  if (!((input_data.size() == kSolidFillCommandLength) ||
      (input_data.size() == kSolidFillCommandLength + kROILength))) {
    DLOGE("Invalid SolidFill config input size %d", input_data.size());
    return -1;
  }

  int i = 0;
  *eye_index = atoi(input_data[i++]);
  if (*eye_index < kLeftEye || *eye_index > kRightEye) {
    DLOGE("Invalid Eye Index %d", *eye_index);
    return -1;
  }

  int32_t red = atoi(input_data[i++]);
  if (red < 0 || red > kMaxSolidFillPixel) {
    DLOGE("Invalid red pixels value %d", red);
    return -1;
  }

  int32_t green = atoi(input_data[i++]);
  if (green < 0 || green > kMaxSolidFillPixel) {
    DLOGE("Invalid green pixels value %d", green);
    return -1;
  }

  int32_t blue = atoi(input_data[i++]);
  if (blue < 0 || blue > kMaxSolidFillPixel) {
    DLOGE("Invalid blue pixels value %d", blue);
    return -1;
  }

  *solidfill_color = (0xff << 24) | (red << 16) | (green << 8) | blue;

  if (input_data.size() == kSolidFillCommandLength + kROILength) {
    solidfill_roi->left = atoi(input_data[i++]);
    solidfill_roi->top = atoi(input_data[i++]);
    solidfill_roi->right = atoi(input_data[i++]);
    solidfill_roi->bottom = atoi(input_data[i++]);
  }

  return 0;
}

int DisplayDbusHandler::HandleSolidFill(const std::vector<char *> &data) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  DisplayComposerImpl *comp_impl = DisplayComposerImpl::GetInstance();
  if (!comp_impl) {
    DLOGE("Failed to get composer impl instance");
    return -1;
  }

  if (data.size() == 0) {
    // Remove the solidfill layers
    return comp_impl->RemoveSolidFillContent();
  }

  uint32_t eye_index;
  uint32_t color;
  LayerRect solidfill_roi;
  int ret = ParseSolidFillArg(data, &eye_index, &color, &solidfill_roi);
  if (ret != 0) {
    return ret;
  }
  ret = comp_impl->ProgramSolidFillContent(eye_index, color, solidfill_roi);

  return ret;
}

int DisplayDbusHandler::ProcessData(int opcode, std::vector<char *> data) {
  std::lock_guard<std::recursive_mutex> obj(dbus_handler_mutex_);
  int ret = 0;
  switch (opcode) {
    case kFrameDump:
      ret = HandleFrameDump(data);
      break;
  case kSetIllumination:
    ret = HandleIllumination(data);
    break;
  case kSolidFill:
    ret = HandleSolidFill(data);
    break;
  default:
    ret = -1;
    DLOGE("opcode %d not supported", opcode);
    break;
  }
  return ret;
}

};  // namespace sdm
