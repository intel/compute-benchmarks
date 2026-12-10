/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "benchmark_main.h"

#include "framework/benchmark_info.h"
#include "framework/configuration.h"
#include "framework/gtest_event_listener.h"
#include "framework/print_device_info.h"
#include "framework/test_case/test_case_statistics.h"
#include "framework/test_map.h"
#include "framework/utility/common_help_message.h"
#include "framework/utility/string_utils.h"
#include "framework/utility/timer_clock.h"
#include "framework/utility/working_directory_helper.h"

#include <cstdint>
#include <gtest/gtest.h>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <sched.h>
#endif

namespace {
// Set CPU affinity to the logical CPUs in the bitmask. Windows pins the whole
// process; Linux pins the calling (main) thread - threads created afterward
// inherit the mask. Returns true only when the affinity in effect matches the
// requested mask exactly, describing the failure in errorMessage otherwise.
bool pinToCpuMask(uint64_t mask, std::string &errorMessage) {
#ifdef _WIN32
    if (SetProcessAffinityMask(GetCurrentProcess(), static_cast<DWORD_PTR>(mask)) == 0) {
        errorMessage = "SetProcessAffinityMask failed with GetLastError()=" + std::to_string(GetLastError());
        return false;
    }
    return true;
#else
    cpu_set_t requested;
    CPU_ZERO(&requested);
    for (int cpu = 0; cpu < static_cast<int>(CpuAffinityMaskArgument::maxCpuCount); ++cpu) {
        if (mask & (1ull << cpu)) {
            CPU_SET(cpu, &requested);
        }
    }
    if (sched_setaffinity(0, sizeof(requested), &requested) != 0) {
        errorMessage = std::string("sched_setaffinity failed with errno=") + std::strerror(errno);
        return false;
    }

    // sched_setaffinity silently intersects the request with the online CPUs and
    // still reports success, so read the mask back and require an exact match.
    cpu_set_t applied;
    CPU_ZERO(&applied);
    if (sched_getaffinity(0, sizeof(applied), &applied) != 0) {
        errorMessage = std::string("sched_getaffinity failed with errno=") + std::strerror(errno);
        return false;
    }
    for (int cpu = 0; cpu < static_cast<int>(CpuAffinityMaskArgument::maxCpuCount); ++cpu) {
        if (CPU_ISSET(cpu, &requested) != CPU_ISSET(cpu, &applied)) {
            errorMessage = "kernel narrowed the mask, CPU " + std::to_string(cpu) + " is offline, does not exist, or is excluded by a cpuset/cgroup or an inherited affinity";
            return false;
        }
    }
    return true;
#endif
}
} // namespace

int BenchmarkMain::printVersion(bool enableWarning, const char *prefix) {
    if (!benchmarkVersion.empty()) {
        std::cout << prefix << benchmarkVersion << std::endl;
        return 0;
    }

    if (enableWarning) {
        std::cerr << "Unknown version. Run CMake with \"-D INCLUDE_VERSION=ON\" to include it in the binary." << std::endl;
        return 1;
    }

    return 0;
}

int BenchmarkMain::generateDocs() {
    const std::string illegalCharacters = " -:='\"<>|{}[]/.,?\\+$";

    const std::string benchmarkName = BenchmarkInfo::get().getBenchmarkName();
    if (containsIllegalCharacters(benchmarkName, illegalCharacters)) {
        std::cerr << "ERROR: benchmark name contains invalid characters.";
        return 1;
    }
    const std::string benchmarkDescription = BenchmarkInfo::get().getBenchmarkDescription();
    if (containsIllegalCharacters(benchmarkDescription, ";")) {
        std::cerr << "ERROR: benchmark description contains invalid characters.";
        return 1;
    }
    std::cout << benchmarkName << ";" << benchmarkDescription << '\n';

    for (const auto &testEntry : TestMap::get()) {
        const std::unique_ptr<TestCaseInterface> &testCase = testEntry.second;
        if (testCase->getApisWithImplementation().empty()) {
            continue;
        }

        const std::string testCaseName = testCase->getTestCaseName();
        if (containsIllegalCharacters(testCaseName, illegalCharacters)) {
            std::cerr << "ERROR: test case \"" << testCaseName << "\" contains illegal characters.";
            return 1;
        }
        const std::string testCaseHelp = testCase->getHelp();
        if (containsIllegalCharacters(testCaseHelp, ";")) {
            std::cerr << "ERROR: help message of test case \"" << testCaseName << "\" contains illegal characters.";
            return 1;
        }
        std::cout << " " << testCaseName << ";" << testCaseHelp << '\n';

        const std::unique_ptr<ArgumentContainer> arguments = testCase->getArguments();
        for (const Argument *argument : arguments->getArguments()) {
            const std::string argumentKey = argument->getKey();
            if (containsIllegalCharacters(argumentKey, illegalCharacters)) {
                std::cerr << "ERROR: argument \"" << argumentKey << "\" in test case\"" << testCaseName << "\" contains illegal characters.";
                return 1;
            }
            const std::string argumentHelp = argument->getExtraHelp();
            if (containsIllegalCharacters(argumentHelp, ";")) {
                std::cerr << "ERROR: help message of argument \"" << argumentKey << "\" in test case\"" << testCaseName << "\" contains illegal characters.";
                return 1;
            }
            std::cout << "  " << argumentKey << ";" << argumentHelp << '\n';
        }
    }

    return 0;
}

int BenchmarkMain::listTestSuites() {
    // InitGoogleTest registers parameterized tests, making suite and test counts
    // available through the reflection API without running any test.
    ::testing::InitGoogleTest(&argc, argv);
    const ::testing::UnitTest *unitTest = ::testing::UnitTest::GetInstance();

    const int testSuiteCount = unitTest->total_test_suite_count();
    int totalTestCount = 0;
    for (int i = 0; i < testSuiteCount; i++) {
        const ::testing::TestSuite *testSuite = unitTest->GetTestSuite(i);
        const int testCount = testSuite->total_test_count();
        totalTestCount += testCount;
        std::cout << testSuite->name() << ';' << testCount << '\n';
    }
    std::cout << "Total: " << testSuiteCount << " test suites, " << totalTestCount << " test cases" << '\n';

    return 0;
}

BenchmarkMain::BenchmarkMain(int argc, char **argv, const std::string benchmarkVersion)
    : argc(argc),
      argv(argv),
      benchmarkVersion(benchmarkVersion) {}

int BenchmarkMain::executeSingleTest(const std::string &testName) {
    const auto &testMap = TestMap::get();
    auto it = testMap.find(testName);
    if (it == testMap.end()) {
        std::cerr << "Unknown test case\n";
        return 1;
    }

    TestCaseInterface *testCase = it->second.get();
    replaceGtestListener<SingleTestGtestListener>();
    if (!testCase->runFromCommandLine(commandLineArguments)) {
        std::cerr << "Error parsing command line\n";
        return 1;
    }
    return 0;
}

int BenchmarkMain::executeAllTests() {
    for (auto &commandLineArgument : commandLineArguments) {
        if (commandLineArgument.getKey().find("gtest_") == 0) {
            commandLineArgument.markAsProcessed();
        }
    }

    if (const auto unprocessedArgs = CommandLineArgument::getUnprocessedArguments(commandLineArguments); !unprocessedArgs.empty()) {
        const auto getKey = +[](const CommandLineArgument *a) { return a->getKey(); };
        std::cerr << CommonHelpMessage::errorIgnoredCommandLineArgs() << joinStrings(", ", unprocessedArgs, getKey) << std::endl;
        return 1;
    }

    replaceGtestListener<AllTestsGtestListener>();
    return RUN_ALL_TESTS();
}

void BenchmarkMain::printHelp() {
    const auto filename = BenchmarkInfo::get().getBenchmarkFilename();
    // clang-format off
    std::cout << BenchmarkInfo::get().getBenchmarkDescription() << "\n"
                 "\n"
                 "The benchmark works in two modes - all-tests mode and single-test mode. They are further described below. "
                 "Global parameters applicable for both modes:\n"
                 << Configuration::get().getHelp(1u) << "\n"
                 "\n"
                 "First mode is the default and it runs all available benchmarks in many predefined configurations. Underlying test engine "
                 "is googletest, so standard googletest arguments like --gtest_filter can be used, if necessary.\n"
                 "\n"
                 "Second mode runs one specific benchmark with custom parameter values. Running benchmarks in this fashion requires "
                 "using --test argument, along with benchmark-specific parameters. All parameters have to be specified, there are no "
                 "default values.\n"
                 "\n"
                 "Example invocations:\n"
                 "\t" << filename << "                                                runs all possible tests\n"
                 "\t" << filename << " --api=ocl                                      runs all possible OpenCL tests\n"
                 "\t" << filename << " --iterations=1000 --csv                        runs all possible tests with 1000 iterations and dumps results as CSV\n"
                 "\t" << filename << " --gtest_filter=<regex>                         runs all tests matching a regular expression\n"
                 "\t" << filename << " --gtest_filter=*TestName*                      runs a test named \"TestName\" in all predefined configurations\n"
                 "\t" << filename << " --test=TestName --someParam=1 --otherParam=30  runs a test named \"TestName\" with specified parameters\n"
                 "\n"
                "All available test cases with their parameters:\n";
    // clang-format on
    for (const auto &entry : TestMap::get()) {
        const TestCaseInterface &testCase = *entry.second.get();
        const std::vector<Api> apis = testCase.getApisWithImplementation();
        if (apis.size() == 0) {
            continue;
        }

        std::cout << '\t' << testCase.getTestCaseName() << " - " << testCase.getHelp();
        std::cout << " Supported compute APIs: " << joinStrings(", ", apis, getUserFriendlyApiName) << ".";

        const std::string helpParameters = testCase.getHelpParameters();
        if (helpParameters.size() != 0) {
            std::cout << " Parameters:\n"
                      << helpParameters;
        } else {
            std::cout << '\n';
        }
        std::cout << '\n';
    }
}

int BenchmarkMain::setupEnvironment() {
    // Kernels will be loaded from the CWD, so we need to ensure we're in the right directory.
    WorkingDirectoryHelper::changeDirectoryToExeDirectory();

    std::string commandLineArgumentsParsingErrors = {};
    if (!CommandLineArgument::parseArguments(argc, argv, commandLineArguments, commandLineArgumentsParsingErrors)) {
        std::cerr << commandLineArgumentsParsingErrors << std::endl;
        return 1;
    }

    if (!Configuration::parseArgumentsForConfiguration(commandLineArguments)) {
        std::cerr << "Error parsing command line\n";
        return 1;
    }

    if (const uint64_t mask = Configuration::get().cpuAffinityMask; mask != 0u) {
        std::string errorMessage{};
        if (!pinToCpuMask(mask, errorMessage)) {
            std::cerr << "ERROR: failed to set CPU affinity mask 0x" << std::hex << mask << std::dec
                      << ": " << errorMessage << std::endl;
            return 1;
        }
        if (!Configuration::get().noHeaders) {
            std::cout << "CPU affinity: pinned to CPUs";
            for (int cpu = 0; cpu < static_cast<int>(CpuAffinityMaskArgument::maxCpuCount); ++cpu) {
                if (mask & (1ull << cpu)) {
                    std::cout << ' ' << cpu;
                }
            }
            std::cout << std::endl;
        }
    }

    TimerClock::initialize();

    return pinToNumaNode();
}

int BenchmarkMain::pinToNumaNode() {
    const NumaNodeArgument &numaNode = Configuration::get().numaNode;
    if (numaNode.isAuto() && !Configuration::get().noHeaders) {
        std::cout << "numaNode=auto: Level Zero tests pinned to the NUMA node of their device" << std::endl;
    }
    const std::optional<uint32_t> node = numaNode.getNode();
    if (!node.has_value()) {
        return 0;
    }
    if (!NumaHelper::isNodeOnline(*node)) {
        std::cerr << "ERROR: numaNode: NUMA node " << *node << " is not online on this system" << std::endl;
        return 1;
    }

    const std::vector<uint32_t> cpus = NumaHelper::getCpusOfNode(*node);
    if (!cpus.empty()) {
        this->numaNodeAffinity = std::make_unique<NumaHelper::ScopedCpuAffinity>(cpus);
        if (!this->numaNodeAffinity->isPinned()) {
            std::cerr << "ERROR: failed to pin to the CPUs of NUMA node " << *node << ": " << this->numaNodeAffinity->getErrorMessage() << std::endl;
            return 1;
        }
    }
    if (!Configuration::get().noHeaders) {
        std::cout << "numaNode=" << *node << ": " << (cpus.empty() ? std::string("the node has no CPUs, not pinned") : "pinned to " + std::to_string(this->numaNodeAffinity->getPinnedCpus().size()) + " CPUs") << std::endl;
    }
    return 0;
}

int BenchmarkMain::main() {
    if (const int result = setupEnvironment(); result != 0) {
        return result;
    }

    const Configuration &configuration = Configuration::get();
    if (configuration.generateDocs) {
        return generateDocs();
    }
    if (configuration.listTestSuites) {
        return listTestSuites();
    }
    if (configuration.hwInfo) {
        DeviceInfo::printAvailableDevices();
        return 0;
    }
    if (configuration.help) {
        printHelp();
        return 0;
    }
    if (configuration.version) {
        return printVersion(true, "");
    }

    if (!Configuration::get().noHeaders) {
        const std::string deviceInfoStr = DeviceInfo::getDeviceInfoString();
        std::cout << deviceInfoStr;
        TestCaseStatistics::setDeviceInfo(deviceInfoStr);
        printVersion(false, "Benchmark version: ");
    }
    ::testing::InitGoogleTest(&argc, argv);
    if (std::string test = configuration.test; test != "") {
        return executeSingleTest(test);
    } else {
        return executeAllTests();
    }
}
