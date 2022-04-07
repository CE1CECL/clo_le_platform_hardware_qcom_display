/*
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __CWB_MANAGER_INTERFACE_H__
#define __CWB_MANAGER_INTERFACE_H__

#include <core/layer_buffer.h>

#include <utils/sys.h>
#include <utils/debug.h>

#include "hw_info_types.h"

namespace sdm {

class CwbManagerInterface;

extern "C" CwbManagerInterface* GetCwbManagerInterface();

class CwbCallback {
 public:
  virtual ~CwbCallback() {}
  virtual void NotifyCwbDone(int32_t display_id, int32_t status, const LayerBuffer& buffer) = 0;
  virtual void TriggerRefresh(int32_t display_id) = 0;
};

class CwbManagerInterface {
 public:
  virtual DisplayError CaptureCwb(uint32_t display_id, const CwbClient client,
                          const LayerBuffer &output_buffer, const CwbConfig &config,
                          CwbCallback *cwb_callback) = 0;
  virtual ~CwbManagerInterface() {}
};

}  // namespace sdm

#endif  //  __CWB_MANAGER_INTERFACE_H__
