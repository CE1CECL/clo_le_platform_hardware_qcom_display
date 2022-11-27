/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include <utils/fence.h>
#include <sys/mman.h>
#include <utils/rect.h>
#include <linux/limits.h>
#include <sys/stat.h>
#include <string.h>
#include <bits/stdc++.h>
#include <list>
#include <vector>
#include "frame_capture_impl.h"

#define __CLASS__ "FrameCaptureImpl"

namespace sdm {

FrameCaptureImpl::FrameCaptureImpl(DisplayInterface *display_intf,
                                   BufferAllocator *buffer_allocator,
                                   BufferSyncHandler *sync_handler)
  :display_intf_(display_intf), buffer_allocator_(buffer_allocator), sync_handler_(sync_handler) {}

int FrameCaptureImpl::Init() {
  // Connect to Dbus server
  int err = DbusQservice::GetInstance().Connect(this);
  if (err) {
    DLOGE("Failed to connect to DBUS service");
    return -1;
  }

  vsync_handle_ = VsyncHandler::GetInstance();
  if (!vsync_handle_) {
    DLOGE("Failed to get Vsync handle");
    return -1;
  }

  uint32_t active_index = 0;
  DisplayError error = display_intf_->GetActiveConfig(&active_index);
  if (error != kErrorNone) {
    DLOGE("GetActiveConfig failed. Error = %d", error);
    return -1;
  }

  error = display_intf_->GetConfig(active_index, &display_config_);
  if (error != kErrorNone) {
    DLOGE("GetConfig failed. Error = %d", error);
    return -1;
  }

  return 0;
}

int FrameCaptureImpl::ParseCWBArg(const std::vector<char *> input_data, CWBPacketData *pkt) {
  CwbConfig &cwb_config = pkt->cwb_config = {};
  int32_t &eye_index = pkt->eye_index = 0;
  int32_t &field_index = pkt->field_index = 0;
  int32_t &frame_dump_count = pkt->frame_dump_count = 0;
  bool &stop_cwb = pkt->stop_cwb = false;

  const int32_t min_arg = 2;
  const int32_t max_arg = 7;
  if (input_data.size() == 0) {
    // Stop signal for CWB dump
    stop_cwb = true;
    metadata_ << "Stop Triggered : " << stop_cwb << std::endl;
    return 0;
  }

  // check for minimum valid arguments
  if (input_data.size() < min_arg || input_data.size() > max_arg) {
    DLOGE("Invalid no of arguments");
    return -1;
  }

  int i = 0;
  eye_index = atoi(input_data[i++]);
  if (eye_index < kEyeLeft && eye_index > kEyeRight) {
    DLOGE("Invalid Eye Index %d", eye_index);
    return -1;
  }

  field_index = atoi(input_data[i++]);
  if (field_index < kAllFSCField && eye_index > kBlueFscField) {
    DLOGE("Invalid Field Index %d", field_index);
    return -1;
  }

  // optional param begin
  if (input_data.size() == max_arg - 4) {
    // client specified only num frames
    frame_dump_count = atoi(input_data[i++]);
    if (frame_dump_count <= 0) {
      DLOGE("Invalid frame dump count");
      return -1;
    }
  }

  cwb_config.tap_point = kLmTapPoint;
  sdm::LayerRect cwb_roi = {};
  if (input_data.size() == max_arg) {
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
  }

  if (input_data.size() == max_arg - 1) {
    // client specified only CWB ROI
    cwb_roi.left = atoi(input_data[i++]);
    cwb_roi.top = atoi(input_data[i++]);
    cwb_roi.right = atoi(input_data[i++]);
    cwb_roi.bottom = atoi(input_data[i++]);
  }

  cwb_config.cwb_roi = cwb_roi;
  metadata_ << "Eye Index : " << eye_index << std::endl;
  metadata_ << "Field Index : " << field_index << std::endl;
  metadata_ << "No of frame dump : " << frame_dump_count << std::endl;
  metadata_ << "infinite start until stop : " << (frame_dump_count == 0) << std::endl;
  metadata_ << "Tap Point : " << cwb_config.tap_point << std::endl;
  metadata_ << "Client CWB ROI [l t r b] : [" << cwb_roi.left <<", " << cwb_roi.top << ", " <<
                cwb_roi.right << ", " << cwb_roi.bottom << "]" << std::endl;

  return 0;
}

int FrameCaptureImpl::SetUpCWBConfig(std::vector<char *> input_data) {
  CWBPacketData pkt;
  if (ParseCWBArg(input_data, &pkt)) {
    DLOGE("Invalid arguments!! Failed to Parse");
    return -1;
  }

  if (pkt.stop_cwb) {
    trigger_cwb_ = false;
    return 0;
  }

  {
    std::lock_guard<std::mutex> lock(cwb_state_lock_);
    if (cwb_state_.cwb_client != kCWBClientNone) {
      DLOGE("CWB is in use with client = %d", cwb_state_.cwb_client);
      return -1;
    }
  }

  DisplayState display_state = {};
  display_intf_->GetDisplayState(&display_state);
  if (display_state == kStateOff) {
    DLOGW("CWB requested on Powered-Off display.");
    return -1;
  }

  int err = UpdateCWBRoiForFSC(pkt.cwb_config.cwb_roi, pkt.eye_index, pkt.field_index,
                               &pkt.cwb_config.cwb_roi);
  if (err) {
    DLOGE("Invalid CWB ROI on Fsc panel");
    return -1;
  }

  sdm::LayerRect disp_rect = {0, 0, static_cast<float>(display_config_.x_pixels),
                              static_cast<float>(display_config_.y_pixels)};
  sdm::LayerRect cwb_rect = pkt.cwb_config.cwb_roi;
  if (!Contains(disp_rect, cwb_rect)) {
    DLOGE("cwb roi is not within display roi");
    return -1;
  }

  sdm::LayerRect actual_roi = pkt.cwb_config.cwb_roi;
  DLOGI("Display cwb_roi: [l t r b] : [%f %f %f %f]", actual_roi.left, actual_roi.top,
         actual_roi.right, actual_roi.bottom);

  if (AllocateOutputBuffers(pkt.cwb_config)) {
    DLOGE("Failed to allocate CWB buffers");
    return -1;
  }
  cwb_config_ = pkt.cwb_config;

  if (SetupCWBFile(available_out_buffer_.front())) {
    DLOGE("Failed to setup CWB file");
    return -1;
  }

  // Register for Vsync
  vsync_handle_->RegisterCallback(this);

  dump_frame_count_ = pkt.frame_dump_count;
  dump_frame_index_ = 0;
  trigger_cwb_ = true;
  // set variable for start condition

  // initialise Async task to sumbit CWB buffer to SDM
  cwb_vsync_future_ = std::async(std::launch::async, [&](){
                                 SubmitCWBConfig();
                                 });

  cwb_dump_future_ = std::async(std::launch::async, [&](){
                                DumpOutputBufferToFile();
                                });

  return 0;
}

void FrameCaptureImpl::DumpOutputBuffer(const BufferInfo &buffer_info, void *base) {
  size_t result = 0;
  if (!base) {
    DLOGE("Buffer base ptr is Null");
    return;
  }
  if (!cwb_fp_) {
    DLOGE("File ptr is null");
    return;
  }

  result = fwrite(base, buffer_info.alloc_buffer_info.size, 1, cwb_fp_);
}

void FrameCaptureImpl::DumpOutputBufferToFile() {
  struct sched_param param = {0};
  param.sched_priority = 2;
  if (sched_setscheduler(0, SCHED_FIFO | SCHED_RESET_ON_FORK, &param) != 0) {
    DLOGE("Couldn't set SCHED_FIFO: %d", errno);
  }

  while (1) {
    {
      // std::lock_guard<std::mutex> lock(cwb_state_lock_);
      std::lock_guard<std::mutex> lock(buffer_manage_lock_);
      if (dump_out_buffer_.empty() && currently_used_buffers_.empty() &&
          (cwb_state_.cwb_status == CWBStatus::kCWBTeardown) && !pending_notify_) {
        TeardownConcurrentWriteback();
        break;
      }
    }

    if (dump_out_buffer_.empty()) {
      usleep(10);
      continue;
    }

    BufferInfo buffer_info = dump_out_buffer_.front();
    DumpOutputBuffer(buffer_info, fd_buffer_base_map_[buffer_info.alloc_buffer_info.fd]);

    {
      std::lock_guard<std::mutex> lock(buffer_manage_lock_);
      available_out_buffer_.push_back(buffer_info);
      dump_out_buffer_.pop_front();
    }
  }
}

int FrameCaptureImpl::SetReadbackBuffer(const BufferInfo &info, shared_ptr<Fence> acquire_fence,
                                        CWBClient client) {
  if ((cwb_state_.cwb_status == CWBStatus::kCWBTeardown) ||
      (Fence::GetStatus(cwb_state_.teardown_frame_retire_fence) != Fence::Status::kSignaled)) {
    DLOGW("CWB teardown is currently undergoing on display");
    return -1;
  }

  if (info.alloc_buffer_info.fd < 0) {
    DLOGE("Bad parameter: fd is null");
    return -1;
  }

  // Configure the output buffer as Readback buffer
  output_buffer_.width = info.alloc_buffer_info.aligned_width;
  output_buffer_.height = info.alloc_buffer_info.aligned_height;
  output_buffer_.unaligned_width = info.buffer_config.width;
  output_buffer_.unaligned_height = info.buffer_config.height;
  output_buffer_.format = info.alloc_buffer_info.format;
  output_buffer_.planes[0].fd = info.alloc_buffer_info.fd;
  output_buffer_.planes[0].stride = info.alloc_buffer_info.stride;
  output_buffer_.acquire_fence = acquire_fence;
  output_buffer_.handle_id = info.alloc_buffer_info.fd;

  if (output_buffer_.format == kFormatInvalid) {
    DLOGW("Format is not supported by SDM");
    return -1;
  }

  cwb_state_.cwb_client = client;
  LayerRect &roi = cwb_config_.cwb_roi;
  LayerRect &full_rect = cwb_config_.cwb_full_rect;
  CwbTapPoint &tap_point = cwb_config_.tap_point;

  DLOGI("CWB config from client: tap_point %d, CWB ROI Rect(%f %f %f %f), "
           "PU_as_CWB_ROI %d, Cwb full rect : (%f %f %f %f)", tap_point,
           roi.left, roi.top, roi.right, roi.bottom, cwb_config_.pu_as_cwb_roi,
           full_rect.left, full_rect.top, full_rect.right, full_rect.bottom);

  DLOGI("Successfully configured the output buffer: cwb_client %d", cwb_state_.cwb_client);

  return 0;
}

void FrameCaptureImpl::NotifyCwbDone(int32_t status, const LayerBuffer& buffer) {
  {
    std::lock_guard<std::mutex> lock(buffer_manage_lock_);
    for (auto it = currently_used_buffers_.begin(); it != currently_used_buffers_.end(); ++it) {
      if (it->alloc_buffer_info.fd == buffer.planes[0].fd) {
        dump_out_buffer_.push_back(*it);
        currently_used_buffers_.erase(it);
        break;
      }
    }
    pending_notify_--;
  }

  metadata_ << "Qtimer: " << GetQtimerTicks() << " Fence Timeline: " <<
              Fence::GetSignalTime(buffer.release_fence) << std::endl;
}

void FrameCaptureImpl::SubmitCWBConfig() {
  while (trigger_cwb_) {
    std::unique_lock<std::mutex> lock(vsync_lock_);
    cv.wait(lock);
    if (available_out_buffer_.empty()) {
      DLOGE("Buffer not available");
      dump_frame_index_++;
      if (dump_frame_count_ && (dump_frame_index_ == dump_frame_count_))  {
        trigger_cwb_ = false;
      }
      continue;
    }

    // submit buffer to CWB manager
    {
      std::lock_guard<std::mutex> lock(buffer_manage_lock_);
      BufferInfo &info = available_out_buffer_.front();
      int ret = SetReadbackBuffer(info, nullptr, kCWBClientFrameDump);
      if (ret) {
        DLOGE("Failed to set readback buffer");
        std::lock_guard<std::mutex> lock(cwb_state_lock_);
        cwb_state_.cwb_status = CWBStatus::kCWBTeardown;
        trigger_cwb_ = false;
        return;
      }
      currently_used_buffers_.push_back(info);
      available_out_buffer_.pop_front();
    }

    DisplayError error = display_intf_->CaptureCwb(output_buffer_, cwb_config_);
    if (error != kErrorNone) {
      DLOGE("Capture CWB failed");
      std::lock_guard<std::mutex> lock(cwb_state_lock_);
      cwb_state_.cwb_status = CWBStatus::kCWBTeardown;
      trigger_cwb_ = false;
      return;
    }

    dump_frame_index_++;
    pending_notify_++;
    if (dump_frame_count_ && (dump_frame_index_ == dump_frame_count_))  {
      trigger_cwb_ = false;
    }
  }
  std::lock_guard<std::mutex> lock(cwb_state_lock_);
  cwb_state_.cwb_status = CWBStatus::kCWBTeardown;
}

int FrameCaptureImpl::TeardownConcurrentWriteback() {
  std::lock_guard<std::mutex> lock(cwb_state_lock_);
  DLOGI("CWB Teardown started");
  if (cwb_state_.cwb_client == kCWBClientNone) {
    return 0;
  }

  dump_frame_count_ = 0;
  // Unmap and Free buffer
  DestroyOutputBuffers();

  cwb_config_ = {};
  output_buffer_ = {};
  cwb_state_.cwb_client = kCWBClientNone;
  cwb_state_.cwb_status = CWBStatus::kCWBAvailable;
  available_out_buffer_.clear();
  dump_out_buffer_.clear();
  currently_used_buffers_.clear();
  trigger_cwb_ = false;
  if (cwb_fp_) {
    fclose(cwb_fp_);
    cwb_fp_ = nullptr;
  }

  vsync_handle_->UnRegisterCallback(this);

  // dumping the metadata
  if (metadata_file_.is_open()) {
    metadata_file_ << metadata_.str();
    metadata_file_.close();
  }
  metadata_.clear();

  return 0;
}

int FrameCaptureImpl::SetupCWBFile(BufferInfo buffer_info) {
  char dir_path[PATH_MAX] = "/data/frame_dump";
  int  status;

  status = mkdir(dir_path, 777);
  if ((status != 0) && errno != EEXIST) {
    DLOGW("Failed to create %s directory errno = %d, desc = %s", dir_path, errno, strerror(errno));
    return -1;
  }

  // Even if directory exists already, need to explicitly change the permission.
  if (chmod(dir_path, 0777) != 0) {
    DLOGW("Failed to change permissions on %s directory", dir_path);
    return -1;
  }

  char dump_file_name[PATH_MAX];

  // File name should in client resolution
  uint32_t width = display_config_.fsc_panel ?
                   buffer_info.alloc_buffer_info.aligned_width * display_config_.num_fsc_fields:
                   buffer_info.alloc_buffer_info.aligned_width;
  uint32_t height = display_config_.fsc_panel ?
                   buffer_info.alloc_buffer_info.aligned_height / display_config_.num_fsc_fields:
                   buffer_info.alloc_buffer_info.aligned_height;
  snprintf(dump_file_name, sizeof(dump_file_name), "%s/output_layer_%dx%d.raw",
           dir_path, width, height);

  cwb_fp_ = fopen(dump_file_name, "w+");
  if (!cwb_fp_) {
    DLOGE("Failed to open output dump file");
    return -1;
  }

  // Setup metadata file
  snprintf(dump_file_name, sizeof(dump_file_name), "%s/metadata.txt", dir_path);
  metadata_file_.open(dump_file_name, std::ios::out | std::ios::trunc);
  if (!metadata_file_.is_open()) {
    DLOGE("Failed to open metadata_fp_ file");
    return -1;
  }

  return 0;
}

int FrameCaptureImpl::UpdateCWBRoiForFSC(sdm::LayerRect cwb_roi, int32_t eye_index,
                                         int32_t field_index, sdm::LayerRect *out_roi) {
  if (!display_config_.fsc_panel) {
    return 0;
  }

  uint32_t lm_width = display_config_.x_pixels / 2;
  uint32_t lm_height = display_config_.y_pixels;
  uint32_t display_height = display_config_.y_pixels / display_config_.num_fsc_fields;

  if (cwb_roi == (sdm::LayerRect){0, 0, 0, 0}) {
    // Client has not specified any ROI, Update the roi based on eye_index and field_index
    out_roi->left = 0;
    out_roi->top = 0;
    out_roi->right = lm_width;
    out_roi->bottom = lm_height;
  } else {
    if ((cwb_roi.top != 0) || (cwb_roi.bottom != display_height)) {
      DLOGE("ROI top and bottom shoudl be 0 and %d", display_height);
      return -1;
    }
    out_roi->left = cwb_roi.left / display_config_.num_fsc_fields;
    out_roi->top = cwb_roi.top;
    out_roi->right = cwb_roi.right / display_config_.num_fsc_fields;
    out_roi->bottom = cwb_roi.bottom * display_config_.num_fsc_fields;
  }

  if (eye_index == kEyeRight) {
    out_roi->left += lm_width;
    out_roi->right += lm_width;
  }

  if (field_index == kRedFscField) {
    out_roi->bottom /= display_config_.num_fsc_fields;
  }
  if (field_index == kGreenFscField) {
    out_roi->top += display_height + 1;
    out_roi->bottom -= display_height;
  }
  if (field_index == kBlueFscField) {
    out_roi->top += display_height * 2 + 1;
  }

  return 0;
}

void FrameCaptureImpl::DestroyOutputBuffers() {
  for (auto it : fd_buffer_base_map_) {
    if (munmap(it.second, output_buffer_.size) != 0) {
      DLOGW("unmap failed with err %d", errno);
    }
  }

  for (auto it : available_out_buffer_) {
    if (buffer_allocator_->FreeBuffer(&it) != 0) {
      DLOGW("FreeBuffer failed");
    }
  }

  for (auto it : dump_out_buffer_) {
    if (buffer_allocator_->FreeBuffer(&it) != 0) {
      DLOGW("FreeBuffer failed");
    }
  }

  for (auto it : currently_used_buffers_) {
    if (buffer_allocator_->FreeBuffer(&it) != 0) {
      DLOGW("FreeBuffer failed");
    }
  }
}

int FrameCaptureImpl::AllocateOutputBuffers(CwbConfig &cwb_config) {
  BufferInfo output_buffer_info = {};

  // Allocate and map output buffer
  const CwbTapPoint &tap_point = cwb_config.tap_point;
  if (display_intf_->GetCwbBufferResolution(&cwb_config, &output_buffer_info.buffer_config.width,
                                            &output_buffer_info.buffer_config.height)) {
    DLOGW("Buffer Resolution setting failed.");
    return -1;
  }

  DLOGI("CWB output buffer resolution: width:%d height:%d tap point:%s",
           output_buffer_info.buffer_config.width, output_buffer_info.buffer_config.height,
           UINT32(tap_point) == 0 ? "LM" : "DSPP");

  output_buffer_info.buffer_config.format = kFormatBGR888;
  output_buffer_info.buffer_config.buffer_count = 1;
  for (int i = 0; i < kCWBBufferDepth; i++) {
    if (buffer_allocator_->AllocateBuffer(&output_buffer_info) != 0) {
      DLOGE("Buffer allocation failed");
      output_buffer_info = {};
      return -1;
    }
    available_out_buffer_.push_back(output_buffer_info);

    void *buffer = mmap(NULL, output_buffer_info.alloc_buffer_info.size, PROT_READ | PROT_WRITE,
                        MAP_SHARED, output_buffer_info.alloc_buffer_info.fd, 0);

    if (buffer == MAP_FAILED) {
      DLOGE("mmap failed with err %d", errno);
      DestroyOutputBuffers();
      output_buffer_info = {};
      return -1;
    }

    fd_buffer_base_map_.insert({output_buffer_info.alloc_buffer_info.fd, buffer});
    output_buffer_info.alloc_buffer_info.fd = -1;
  }

  return 0;
}

void FrameCaptureImpl::OnVsync() {
  std::lock_guard<std::mutex> lock(vsync_lock_);
  cv.notify_all();
}

int FrameCaptureImpl::ProcessData(int opcode, std::vector<char *> data) {
  int ret = 0;
  switch (opcode) {
    case SET_FRAME_DUMP_CONFIG:
      ret = SetUpCWBConfig(data);
      break;
    default:
      ret = -1;
      DLOGE("opcode %d not supported", opcode);
      break;
  }
  return ret;
}

uint64_t FrameCaptureImpl::GetQtimerTicks() {
  uint64_t ticks = 0;
#if defined(TARGET_ARM64)
  asm volatile("mrs %0, cntvct_el0" : "=r" (ticks));
#else
  uint64_t lsb = 0, msb = 0;
  asm volatile("mrrc p15, 1, %[lsb], %[msb], c14"
                  : [lsb] "=r" (lsb), [msb] "=r" (msb));
  ticks = ((uint64_t)msb << 32) | lsb;
#endif
  return ticks;
}

}  // namespace sdm
