/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#ifndef __COMPOSER_DEBUGGER_H__
#define __COMPOSER_DEBUGGER_H__

#include <core/sdm_types.h>
#include <debug_handler.h>
#include <stdio.h>
#include <stdarg.h>
#include <cutils/trace.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>

#include <bitset>
#include <cstdlib>
#include <cassert>


namespace sdm {
using display::DebugHandler;

#undef LOG_TAG
#define LOG_TAG "SDM"

enum {
       NONE,
       ERROR,
       WARNING,
       INFO,
       DEBUG,
       VERBOSE,
       SET_GET_PROP
};

class DisplayHalDebugger : public DebugHandler {
 public:
  DisplayHalDebugger();
  static inline DebugHandler* Get() { return &debug_handler_; }
  void config_debug_level(void);
  static void DebugAll(bool enable, int verbose_level);

  // DebugHandler methods
  virtual void Error(const char *format, ...);
  virtual void Warning(const char *format, ...);
  virtual void Info(const char *format, ...);
  virtual void Debug(const char *format, ...);
  virtual void Verbose(const char *format, ...);
  virtual void BeginTrace(const char *class_name, const char *function_name,
                          const char *custom_string);
  virtual void EndTrace();
  virtual int GetProperty(const char *property_name, int *value);
  virtual int GetProperty(const char *property_name, char *value);

 private:
  static DisplayHalDebugger debug_handler_;
  std::bitset<32> log_mask_;
  int verbose_level_ = ERROR;
};

}  // namespace sdm

#endif  // __COMPOSER_DEBUGGER_H__
