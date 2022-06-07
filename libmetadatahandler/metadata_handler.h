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

#ifndef __METADATA_HANDLER_H__
#define __METADATA_HANDLER_H__

#include <mutex>
#include <map>
#include <thread>
#include <atomic>
#include <cstring>
#include <cstdint>
#include <log/log.h>
#include <poll.h>
#include <fcntl.h>
#include <unistd.h>

namespace metadata_handler {

// This has to be implemented by client for callbacks
class MetadataCallbackHandler {
 public:

  /*! @brief Event handler for GainMesh event. */
  virtual void OnGainMeshDone(int unique_id, bool success) = 0;

  /*! @brief Event handler for Illumination event. */
  virtual void OnIlluminationDone(bool success) = 0;

 protected:
   virtual ~MetadataCallbackHandler() { }
};

struct ClientContext {
  MetadataCallbackHandler *handler = nullptr;
};

struct GainMeshInfo {
  int unique_id;           // unique id per buffer
  int buffer_fds[5] = {};  // field buffer fd's per eye (3 or 5 fields)
};

class MetadataHandler {
 public:
  static MetadataHandler *GetInstance();

  static std::mutex mutex_;
  ~MetadataHandler();

  int RegisterClient(MetadataCallbackHandler *handler, uint32_t *client_id);
  int UnregisterClient(const uint32_t& client_id);
  int SetGainMesh(const uint32_t& client_id, const GainMeshInfo& left_eye,
                  const GainMeshInfo& right_eye);
  int SetIllumination(const uint32_t& client_id, const int &illumination_level);

 private:
  static void GlinkThreadRoutine(MetadataHandler *handler);

  static MetadataHandler *metadata_handler_;
  static std::atomic<uint32_t> next_client_id_;

  enum kMetadataCommand {
    kMetadataGainMesh = 1,
    kMetadataIllumunation = 2,
  };

  struct DisplayGLinkPacket {
    uint32_t command_id;
    uint32_t client_id;
    uint32_t data[100];
  };

  int GlinkInit();
  int GlinkWrite();
  int GlinkRead();
  int GlinkDeInit();

  int glink_channel_fd_ = -1;
  int wakeup_pipe_[2] = {-1, -1};
  std::thread glink_read_thread_;
  std::map<uint32_t, ClientContext> context_map_;
};

}  // namespace metadata_handler

#endif  // __METADATA_HANDLER_H__
