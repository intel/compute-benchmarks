/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/utility/command_line_argument.h"
#include "framework/utility/numa_helper.h"

#include <memory>
#include <string>

class BenchmarkMain {
  public:
    BenchmarkMain(int argc, char **argv, const std::string benchmarkVersion);
    int main();

  private:
    int argc;
    char **argv;
    const std::string benchmarkVersion;
    CommandLineArguments commandLineArguments = {};
    std::unique_ptr<NumaHelper::ScopedCpuAffinity> numaNodeAffinity{};

    int setupEnvironment();
    int pinToNumaNode();

    int printVersion(bool enableWarning, const char *prefix);
    void printHelp();
    int generateDocs();
    int listTestSuites();

    int executeSingleTest(const std::string &testName);
    int executeAllTests();
};
