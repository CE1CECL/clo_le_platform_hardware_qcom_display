/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_BUFFER_SYNC_HANDLER_H__
#define __COMPOSER_BUFFER_SYNC_HANDLER_H__

#include <core/buffer_sync_handler.h>
namespace sdm {

class DisplayHalBufferSyncHandler : public BufferSyncHandler {
 public:
  DisplayHalBufferSyncHandler();
  virtual ~DisplayHalBufferSyncHandler() {}

  int SyncWait(int fd, int timeout);
  int SyncMerge(int fd1, int fd2, int *merged_fd);
  void GetSyncInfo(int fd, std::ostringstream *os);
  uint64_t GetSignalTime(int fd);
};

}  // namespace sdm
#endif  // __COMPOSER_BUFFER_SYNC_HANDLER_H__
