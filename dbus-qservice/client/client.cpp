/*
 * Copyright (c) 2022-2023 Qualcomm Innovation Center, Inc. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause-Clear
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string>
#include <vector>

#include "display_client_impl.h"


int main(int argc, char **argv) {
  std::vector<std::string> args;
  if (argc < 2) {
    fprintf(stderr, "invalid arguments\n");
    return -1;
  }

  for (int i = 1; i < argc; i++) {
    std::string arg = argv[i];
    args.push_back(arg);
  }

  if (DisplayClientImpl::GetInstance().SendDisplayCommand(args) != 0) {
    printf("failed to send the command\n");
    return -1;
  }
  printf("command successfully sent\n");

  return 0;
}
