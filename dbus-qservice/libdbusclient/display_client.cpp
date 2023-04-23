/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <stdint.h>
#include <stdarg.h>
#include <vector>
#include <string>
#include "display_client.h"
#include "display_client_impl.h"

void GetCommandArgs(int opcode, va_list &varg, std::vector<std::string> *cmd) {
  cmd->push_back(std::to_string(opcode));
  if (opcode == kFrameDump) {
    // <eye index> <field index> <frame count> <ROI [l t r b]>
    for (int i = 0; i < 7; i++) {
      int val = va_arg(varg, int32_t);
      cmd->push_back(std::to_string(val));
    }
  } else if (opcode == kSetIllumination) {
    // <eye index> <Illumination Value>
    for (int i = 0; i < 2; i++) {
      int val = va_arg(varg, int32_t);
      cmd->push_back(std::to_string(val));
    }
  }
}

int32_t SetDisplayParam(int32_t opcode, ...) {
  std::vector<std::string> cmd;
  va_list varg;
  va_start(varg, opcode);
  GetCommandArgs(opcode, varg, &cmd);

  return DisplayClientImpl::GetInstance().SendDisplayCommand(cmd);
}
