/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/


#define __CLASS__ "DisplayHalBufferSyncHandler"
#include <utils/fence.h>
#include <sync/sync.h>
#include <cerrno>

#include "composer_debugger.h"
#include "composer_buffer_sync_handler.h"

namespace sdm {

DisplayHalBufferSyncHandler::DisplayHalBufferSyncHandler() {
  Fence::Set(this);
}

int DisplayHalBufferSyncHandler::SyncWait(int fd, int timeout) {
  // Assume invalid fd as signaled.
  if (fd < 0) {
    return 0;
  }

  int error = 0;
  if ((error = sync_wait(fd, timeout)) != 0) {
    if (errno == ETIME) {
      error = -ETIME;
    }
    if (timeout != 0) {
      DLOGW("sync_wait fd = %d, timeout = %d ms, err = %d : %s", fd, timeout, errno,
            strerror(errno));
    }
    return error;
  }

  return 0;
}

int DisplayHalBufferSyncHandler::SyncMerge(int fd1, int fd2, int *merged_fd) {
  // Caller owns fds, hence, if
  //  one of the fence fd is invalid, create dup of valid fd and set to merged fd.
  //  both fence fds are same, create dup of one of the fd and set to merged fd.
  *merged_fd = -1;
  if (fd1 < 0) {
    *merged_fd = dup(fd2);
  } else if ((fd2 < 0) || (fd1 == fd2)) {
    *merged_fd = dup(fd1);
  } else {
    *merged_fd = sync_merge("SyncMerge", fd1, fd2);
  }

  return 0;
}

void DisplayHalBufferSyncHandler::GetSyncInfo(int fd, std::ostringstream *os) {
  struct sync_file_info *file_info = sync_file_info(fd);
  if (!file_info) {
    return;
  }

  *os << "SYNC_File status:: " << file_info->status;
  *os << ", name: " << file_info->name;
  *os << ", num_fences: " << file_info->num_fences;

  struct sync_fence_info *fence_info = sync_get_fence_info(file_info);
  if (!fence_info) {
    return;
  }

  for (size_t i = 0; i < file_info->num_fences; i++) {
    *os << ", fence[" << i << "]:: ";
    *os << "status: " << fence_info[i].status;
    *os << ", drv_name: " << fence_info[i].driver_name;
    *os << ", obj_name: " << fence_info[i].obj_name;
    *os << ", ts: " << fence_info[i].timestamp_ns;
  }
}

uint64_t DisplayHalBufferSyncHandler::GetSignalTime(int fd) {
  if (fd == -1) {
    return 0;
  }

  struct sync_file_info *file_info = sync_file_info(fd);
  if (!file_info) {
    return 0;
  }

  if (file_info->status != 1) {
    const auto status = file_info->status;
    DLOGE("sync_file_info contains an error: <%d> for fd: <%d>", status, fd);
    sync_file_info_free(file_info);
    return 0;
  }

  uint64_t timestamp = 0;
  struct sync_fence_info* pinfo = sync_get_fence_info(file_info);
  for (size_t i = 0; i < file_info->num_fences; i++) {
    if (pinfo[i].timestamp_ns > timestamp) {
      timestamp = pinfo[i].timestamp_ns;
    }
  }

  return timestamp;
}

}  // namespace sdm


