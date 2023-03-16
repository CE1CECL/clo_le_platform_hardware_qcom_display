/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#ifndef __DISPLAY_CLIENT_H__
#define __DISPLAY_CLIENT_H__

#include <vector>

// Commands opcodes
enum DisplayOpcodes {
  kFrameDump = 1,
  // <opcode = 1> <eye index> <field index> <frame count> <ROI>
  // eye index (type int32_t):  left eye = 0, right eye = 1
  // field inded (type int32_t): All FSC field = 0, R field = 1, G field = 2, B field = 3
  // frame count (type int32_t): Number of frames to be dumped
  // ROI (type int32_t): ROI of the Display [left top right bottom]
  kSetIllumination = 2,
  // <opcode = 2> <eye index> <Illumination Value>
  // eye index (type int32_t):  left eye = 0, right eye = 1
  // Illumination Value (type int32_t):  Range(0, 1023)
};

extern "C" {
  /*! @brief Method to Sets display parameter.

    @details Client should send the @DisplayOpcodes along with parameter.

    @param[in] opcode : \link DisplayOpcodes \endlink

    @param[in] ... : variable argument with type associated with opcode

    @return success= 0 Failed = -1
  */
  int32_t SetDisplayParam(int32_t opcode, ...);
}

#endif  // __DISPLAY_CLIENT_H__
