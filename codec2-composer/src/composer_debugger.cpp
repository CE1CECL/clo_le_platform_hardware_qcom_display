/*
 * Copyright (c) 2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
*/

#include <stdio.h>
#include <stdlib.h>
#include <display_properties.h>
#include <cutils/properties.h>
#include <android/log.h>
#include "composer_debugger.h"

namespace sdm {

DisplayHalDebugger DisplayHalDebugger::debug_handler_;

void DisplayHalDebugger::DebugAll(bool enable, int verbose_level) {
  if (enable) {
    debug_handler_.log_mask_ = 0x7FFFFFFF;
    if (verbose_level) {
      // Enable verbose scalar logs only when explicitly enabled
      debug_handler_.log_mask_[kTagScalar] = 0;
    }
    debug_handler_.verbose_level_ = verbose_level;
  } else {
    debug_handler_.log_mask_ = 0x1;   // kTagNone should always be printed.
    debug_handler_.verbose_level_ = 0;
  }

  DebugHandler::SetLogMask(debug_handler_.log_mask_);
}

static void Log(const char *prefix, const char *format, va_list list) {
  vprintf(format, list);
  printf("\n");
}

void DisplayHalDebugger::config_debug_level(void) {
  FILE *fp = NULL;
  // File to configure debug level
  fp = fopen("/data/misc/display/sdm_dbg_cfg.txt", "r");
  if (fp) {
      fscanf(fp, "%d", &verbose_level_);
      DebugAll(true /* enable */, verbose_level_);
      printf("\n sdm debug level configured to %d\n", verbose_level_);
      fclose(fp);
  } else {
      printf("opening /data/misc/display/sdm_dbg_cfg.txt failed errno = %d, desc = %s \n",
             errno, strerror(errno));
  }
}

void DisplayHalDebugger::Error(const char *format, ...) {
  if (verbose_level_ > NONE) {
      va_list list;
      va_start(list, format);
      __android_log_vprint(ANDROID_LOG_ERROR, LOG_TAG, format, list);
      va_end(list);
  }
}

void DisplayHalDebugger::Warning(const char *format, ...) {
  if (verbose_level_ > ERROR) {
      va_list list;
      va_start(list, format);
      __android_log_vprint(ANDROID_LOG_WARN, LOG_TAG, format, list);
      va_end(list);
  }
}

void DisplayHalDebugger::Info(const char *format, ...) {
  if (verbose_level_ > WARNING) {
      va_list list;
      va_start(list, format);
      __android_log_vprint(ANDROID_LOG_INFO, LOG_TAG, format, list);
      va_end(list);
  }
}

void DisplayHalDebugger::Debug(const char *format, ...) {
  if (verbose_level_ > INFO) {
      va_list list;
      va_start(list, format);
      __android_log_vprint(ANDROID_LOG_DEBUG, LOG_TAG, format, list);
      va_end(list);
  }
}

void DisplayHalDebugger::Verbose(const char *format, ...) {
  if (verbose_level_ > DEBUG) {
      va_list list;
      va_start(list, format);
      __android_log_vprint(ANDROID_LOG_VERBOSE, LOG_TAG, format, list);
      va_end(list);
  }
}

int DisplayHalDebugger::GetProperty(const char *property_name, int *value) {
  char property[PROPERTY_VALUE_MAX];

  if (property_get(property_name, property, NULL) > 0) {
    *value = atoi(property);
    return kErrorNone;
  }

  return kErrorNotSupported;
}

int DisplayHalDebugger::GetProperty(const char *property_name, char *value) {
  if (property_get(property_name, value, NULL) > 0) {
    return kErrorNone;
  }

  return kErrorNotSupported;
}

DisplayHalDebugger::DisplayHalDebugger() {
  DebugHandler::Set(DisplayHalDebugger::Get());
  config_debug_level();
}

void DisplayHalDebugger::BeginTrace(const char *class_name, const char *function_name,
                                       const char *custom_string) {
  ATRACE_BEGIN(function_name);
}

void DisplayHalDebugger::EndTrace() {
  ATRACE_END();
}

}  // namespace sdm
