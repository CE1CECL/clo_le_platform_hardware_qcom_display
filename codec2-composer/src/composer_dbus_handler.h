/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_DBUS_HANDLER_H__
#define __COMPOSER_DBUS_HANDLER_H__


#include <core/core_interface.h>
#include <frame_capture_intf.h>
#include <string>
#include <mutex>
#include <vector>

#include "qservice.h"

namespace sdm {

class DisplayDbusHandler : public CallbackQService {
 public:
  DisplayDbusHandler(DisplayInterface *display_intf, BufferAllocator *buffer_allocator,
                     BufferSyncHandler *sync_handler) : display_intf_(display_intf),
                     buffer_allocator_(buffer_allocator), sync_handler_(sync_handler) {}
  ~DisplayDbusHandler() {}
  void NotifyCwbDone(int32_t status, const LayerBuffer& buffer);
  int Init();
  int DeInit();
  void SetFCMSessionType(bool is_secure);
  int ProcessData(int opcode, std::vector<char *> data) override;

 private:
  int HandleIllumination(std::vector<char *> data);
  int ParseIlluminationArg(std::vector<char *> input_data, uint32_t *eye_index,
                           IlluminationConfig *config);
  int HandleFrameDump(std::vector<char *> data);
  int ParseCWBArg(const std::vector<char *> &input_data, CWBPacketData *pkt);
  int HandleSolidFill(const std::vector<char *> &data);
  int ParseSolidFillArg(const std::vector<char *> &input_data, uint32_t *eye_index,
                        uint32_t *solidfill_color, LayerRect *roi);
  DisplayInterface *display_intf_ = nullptr;
  BufferAllocator *buffer_allocator_ = nullptr;
  BufferSyncHandler *sync_handler_ = nullptr;
  FrameCaptureIntf *frame_capture_ = nullptr;
  std::recursive_mutex dbus_handler_mutex_;

  static const uint32_t kMaxSolidFillPixel = 255;
  static const uint32_t kSolidFillCommandLength = 4;
  static const uint32_t kROILength = 4;
};

};  // namespace sdm

#endif  // __COMPOSER_DBUS_HANDLER_H__
