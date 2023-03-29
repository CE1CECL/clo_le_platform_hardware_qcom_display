/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include "composer_display_impl.h"

#define __CLASS__ "DisplayComposer"

namespace sdm {

DisplayComposer * DisplayComposer::GetInstance() {
  return DisplayComposerImpl::GetInstance();
}

int DisplayComposer::ReleaseInstance() {
  return DisplayComposerImpl::ReleaseInstance();
}

};  // namespace sdm
