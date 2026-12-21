/*
 * Copyright (C) 2022-2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/configuration.h"

#include "framework/benchmark_info.h"

std::unique_ptr<Configuration> Configuration::instance = {};

Configuration::Configuration()
    : help(*this, "help", "Shows this message"),
      version(*this, "version", "Shows benchmark version"),
      hwInfo(*this, "hwInfo", "Shows available devices"),
      generateDocs(*this, "generateDocs", "Generate .md file describing available tests"),
      listTestSuites(*this, "listTestSuites", "List all test suites with the number of test cases in each"),
      oclPlatformIndex(*this, "oclPlatformIndex", "OpenCL platform index"),
      oclDeviceIndex(*this, "oclDeviceIndex", "OpenCL device index inside the platform"),
      useOOQ(*this, "useOOQ", "Use out of order queue if it is supported"),
      l0DriverIndex(*this, "l0DriverIndex", "LevelZero driver index"),
      l0DeviceIndex(*this, "l0DeviceIndex", "LevelZero device index inside the driver"),
      urPlatformIndex(*this, "urPlatformIndex", "UR adapter index"),
      urDeviceIndex(*this, "urDeviceIndex", "UR device index inside the adapter"),
      vkDeviceIndex(*this, "vkDeviceIndex", "Vulkan physical device index"),
      vkEnableValidation(*this, "vkEnableValidation", "Enable the Vulkan validation layer"),
      olDeviceIndex(*this, "olDeviceIndex", "Liboffload device index"),
      test(*this, "test", "Selects particular test for execution. All arguments of the test must be provided"),
      subDeviceSelection(*this, "subDeviceSelection", "Device to be used in the benchmarks. Might be ignored by some specific tests"),
      csv(*this, "csv", "dump results in CSV format for easy imports to spreadsheets"),
      verbose(*this, "verbose", "dump results from all iterations"),
      interactivePrints(*this, "interactivePrints", "display test name before running it. May cause unexcpected results when redirecting output to files."),
      iterations(*this, "iterations", "select how many times each test will be run"),
      warmupIterations(*this, "warmupIterations", "select how many warmup iterations will be run before actual test iterations"),
      warmupTime(*this, "warmupTime", "minimum time in milliseconds the warmup iterations take; warmup iterations are repeated until both warmupIterations and warmupTime are reached; 0 runs exactly warmupIterations"),
      trimOutliers(*this, "trimOutliers", "percentage of samples to trim from each end before computing statistics (0-49)"),
      sleepFor(*this, "sleepFor", "sleep for specified amount of time after running each test, in milliseconds"),
      cpuAffinityMask(*this, "cpuAffinityMask", "pin the benchmark to the given logical CPUs (up to 64, bit i = CPU i), as a bitmask - decimal or 0x-prefixed hex (e.g. 5 or 0x5 = CPU0+CPU2), a CPU list (e.g. 0,2,4-7), or a core-type keyword on Intel hybrid CPUs: p-cores / e-cores for every CPU of that type. Core types are detected via CPUID and intersected with the CPUs this process may run on; on a non-hybrid CPU a core-type keyword is a no-op rather than an error. Threads and child processes inherit the mask; 0 (default) leaves CPU affinity untouched, so use 1 to pin to CPU0 alone"),
      numaNode(*this, "numaNode", "run the benchmark on the CPUs of a NUMA node (Linux only). auto pins each Level Zero test to the node of the device selected by --l0DeviceIndex. Tests that measure one of several devices (UsmHostCopyAllDevices) pin to the node of the measured device instead. A node index pins the whole benchmark to that node at startup, and tests that place their host buffers take them from that node. Host buffers of other allocations keep the placement of the driver: in a context of several devices, the node of the device closest to the node of the benchmark thread when its CPUs or memory policy name one node, else the node of the first device of the context. not given (default) changes nothing"),
      selectedApi(*this, "api", "Compute API to be used"),
      noIntelExtensions(*this, "no-intel-extensions", "do not run benchmark requiring Intel specific extensions"),
      dumpCommandLines(*this, "dumpCommandLines", "output commandline arguments to run the each test"),
      allowLimitedTests(*this, "allowLimitedTests", "allow only limited scenarios to be run"),
      noop(*this, "noop", "do not run any tests, only print their names and parameters"),
      noHeaders(*this, "noHeaders", "Do not print any informational messages at the top of the output"),
      noColumnNames(*this, "noColumnNames", "Do not print column names at the top of the output"),
      noProgressBar(*this, "noProgressBar", "Do not show the progress bar during benchmark execution"),
      htmlOutput(*this, "htmlOutput", "Write results to an HTML file at the given path"),
      mdOutput(*this, "mdOutput", "Write results to a Markdown file at the given path"),
      doNotPrintBandwidth(*this, "doNotPrintBandwidth", "Make every results that are normally in [GB/s] to be printed in [us]"),
      dumpErrorsImmediately(*this, "dumpErrorsImmediately", "print errors to stdout immediately after they happen, not at the end of the run"),
      argFilter(*this, "argFilter", "filter tests by their arguments"),
      testFilter(*this, "testFilter", "filter tests by their names"),
      returnSubmissionTimeInsteadOfWorkloadTime(*this, "forceSubmissionProfiling", "Overrides profiling to return submission time instead of workload time"),
      markTimers(*this, "markTimers", "Provides prints around Timer Start & End"),
      useOsTimer(*this, "useOsTimer", "measure CPU time with the clock of the operating system instead of the CPU time stamp counter. Only changes Windows on x64, where the clock of the operating system has a 100 ns resolution"),
      measurePower(*this, "measurePower", "Measures power and energy in supported benchmarks"),
      verify(*this, "verify", "Verifies results after every iteration in supported benchmarks, outside of the timed region. --verificationMode selects how much is checked"),
      verificationMode(*this, "verificationMode", "How much --verify checks. light checks one element per 256 work groups and barely changes the measured result. complete checks every element; a benchmark may then run a different kernel, so results are not comparable with runs without --verify"),
      printAllResults(*this, "printAllResults", "Prints all test results"),
      printHistogram(*this, "printHistogram", "Prints a histogram of the result distribution across all iterations for each benchmark (default/verbose output only; ignored for --csv and --noop)"),
      printTimerWindow(*this, "printTimerWindow", "Prints for each benchmark the median time between the start and the end of its CPU timer measurements, warmup included, in ns (default/verbose output only; ignored for --csv and --noop)"),
      profilerType(*this, "profilerType", "If supported by the benchmark, dictates the profiler/statistic used/reported by the benchmark"),
      extended(*this, "extended", "Run the benchmark with extended parameters"),
      reducedSizeCAL(*this, "reducedSizeCAL", "Run benchmark with lower buffer size"),
      additionalConfiguration(*this) {
    help = false;
    version = false;
    hwInfo = false;
    generateDocs = false;
    listTestSuites = false;

    oclPlatformIndex = -1;
    oclDeviceIndex = 0;

    l0DriverIndex = 0;
    l0DeviceIndex = 0;

    vkDeviceIndex = 0;

    urPlatformIndex = 0;
    urDeviceIndex = 0;

    olDeviceIndex = 0;

    useOOQ = true;

    test = "";
    csv = false;
    verbose = false;
    interactivePrints = false;
    warmupIterations = 10;
    warmupTime = 50;
    trimOutliers = 0;
    iterations = 100;
    sleepFor = 20;
    cpuAffinityMask = 0;
    numaNode = NumaNodeArgument::Mode::None;
    selectedApi = Api::All;
    noIntelExtensions = false;
    dumpCommandLines = false;
    allowLimitedTests = false;
    subDeviceSelection = DeviceSelection::Root;
    noop = false;
    noHeaders = false;
    noColumnNames = false;
    noProgressBar = false;
    htmlOutput = "";
    mdOutput = "";
    doNotPrintBandwidth = false;
    dumpErrorsImmediately = false;
    argFilter = std::vector<std::string>();
    testFilter = std::vector<std::string>();
    returnSubmissionTimeInsteadOfWorkloadTime = false;
    profilerType = ProfilerType::Timer;
    verify = false;
    verificationMode = VerificationMode::Light;

    extended = false;
}

bool Configuration::parseArgumentsForConfiguration(CommandLineArguments &arguments) {
    loadDefaultConfiguration();
    auto configuration = Configuration::instance.get();

    configuration->iterations.markAsUnparsed();
    configuration->warmupIterations.markAsUnparsed();

    for (auto &argument : arguments) {
        if (!configuration->parseArgument(argument)) {
            return false;
        }
    }

    configuration->applyBenchmarkIterationDefaults();

    if (!configuration->validateArguments()) {
        return false;
    }

    if (configuration->csv) {
        configuration->printType = Configuration::PrintType::Csv;
    }
    if (configuration->verbose) {
        configuration->printType = Configuration::PrintType::DefaultWithVerbose;
    }
    if (configuration->noop) {
        configuration->printType = Configuration::PrintType::Noop;
    }

    return true;
}

void Configuration::applyBenchmarkIterationDefaults() {
    const auto &benchmarkInfo = BenchmarkInfo::get();
    if (!iterations.wasParsed()) {
        if (const auto benchmarkIterations = benchmarkInfo.getDefaultIterations(); benchmarkIterations.has_value()) {
            iterations = benchmarkIterations.value();
            iterations.markAsUnparsed();
        }
    }
    if (!warmupIterations.wasParsed()) {
        if (const auto benchmarkWarmup = benchmarkInfo.getDefaultWarmupIterations(); benchmarkWarmup.has_value()) {
            warmupIterations = benchmarkWarmup.value();
            warmupIterations.markAsUnparsed();
        }
    }
}

void Configuration::loadDefaultConfiguration() {
    DEVELOPER_WARNING_IF(Configuration::instance != nullptr, "Configuration parsed multiple times");
    Configuration::instance = std::make_unique<Configuration>();
}

Configuration &Configuration::get() {
    FATAL_ERROR_IF(Configuration::instance == nullptr, "Configuration was not parsed");
    return *Configuration::instance;
}

bool Configuration::validateArgumentsExtra() const {
    if (csv && verbose) {
        return false;
    }
    if (trimOutliers >= 50) {
        return false;
    }
    return true;
}
