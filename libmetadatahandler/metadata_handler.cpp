/*
Copyright (c) 2022 Qualcomm Innovation Center, Inc. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted (subject to the limitations in the
disclaimer below) provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.

    * Redistributions in binary form must reproduce the above
      copyright notice, this list of conditions and the following
      disclaimer in the documentation and/or other materials provided
      with the distribution.

    * Neither the name of Qualcomm Innovation Center, Inc. nor the names of its
      contributors may be used to endorse or promote products derived
      from this software without specific prior written permission.

NO EXPRESS OR IMPLIED LICENSES TO ANY PARTY'S PATENT RIGHTS ARE
GRANTED BY THIS LICENSE. THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT
HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "metadata_handler.h"

#define __CLASS__ "MetadataHandler"

namespace metadata_handler {

std::atomic<uint32_t> MetadataHandler::next_client_id_(1);
MetadataHandler *MetadataHandler::metadata_handler_ = nullptr;
std::mutex MetadataHandler::mutex_;

MetadataHandler *MetadataHandler::GetInstance() {
  std::lock_guard<std::mutex> guard(MetadataHandler::mutex_);
  if (metadata_handler_ == nullptr) {
    metadata_handler_ = new MetadataHandler();
  }

  return metadata_handler_;
}

MetadataHandler::~MetadataHandler() {
  // Deinit glink
}

int MetadataHandler::RegisterClient(MetadataCallbackHandler *handler, uint32_t *client_id) {
  std::lock_guard<std::mutex> guard(MetadataHandler::mutex_);
  metadata_handler_->context_map_[next_client_id_] = ClientContext{handler};
  *client_id = next_client_id_++;

  return 0;
}

int MetadataHandler::UnregisterClient(const uint32_t& client_id) {
  std::lock_guard<std::mutex> guard(MetadataHandler::mutex_);

  auto &context_map = metadata_handler_->context_map_;
  if (context_map.find(client_id) == context_map.end()) {
    ALOGE("Failed to find context for client: %d", client_id);
    return -1;
  }

  context_map.erase(client_id);

  return 0;
}

int MetadataHandler::SetGainMesh(const uint32_t& client_id, const GainMeshInfo& left_eye,
                                 const GainMeshInfo& right_eye) {
  std::lock_guard<std::mutex> guard(MetadataHandler::mutex_);
  // glink(gainmeshinfo)

  auto &context_map = metadata_handler_->context_map_;
  if (context_map.find(client_id) == context_map.end()) {
    ALOGE("Failed to find context for client: %d", client_id);
    return -1;
  }

  auto &callback = context_map[client_id].handler;
  ALOGI("Notify Gain mesh done for client: %d", client_id);
  callback->OnGainMeshDone(left_eye.unique_id, true);
  callback->OnGainMeshDone(right_eye.unique_id, true);

  return 0;
}

int MetadataHandler::SetIllumination(const uint32_t& client_id, const int &illumination_level) {
  std::lock_guard<std::mutex> guard(MetadataHandler::mutex_);
  // glink(illumination_level)

  auto &context_map = metadata_handler_->context_map_;
  if (context_map.find(client_id) == context_map.end()) {
    ALOGE("Failed to find context for client: %d", client_id);
    return -1;
  }

  auto &callback = context_map[client_id].handler;
  ALOGI("Notify illumination update for client: %d level:%d", client_id, illumination_level);
  callback->OnIlluminationDone(true);

  return 0;
}


}  // namespace metadata_handler
