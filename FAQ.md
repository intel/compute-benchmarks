# Frequently asked questions



### Does it support Windows?
Yes.



### Does it support Linux?
Yes.



### What's the difference between memory_benchmark_ocl and memory_benchmark?
Binaries named with *_ocl* and *_l0* suffixes, such as *memory_benchmark_ocl*, are single-API benchmarks, meaning they enable tests in only one API and do not load unnecessary libraries. On the other hand *memory_benchmark* loads both OpenCL and Level Zero libraries and runs tests in both APIs for convenience. This may introduce some additional overhead, so it's best to use single-API binaries for serious tests.



### Do they work on any GPU?
Binaries have been designed to run on any platform support by the OpenCL and Level Zero drivers. If you get any errors or crashes, it is very likely to be related to improper configuration or some fundamental flaws in the drivers. If your environment is confirmed to be correct and you still experience problems, please file an issue.



### How does it work?
ComputeBenchmarks is divided into multiple binaries. Every binary tests a specific aspect of the GPU and/or driver. Every binary defines a set of named test cases, which can have multiple parameters. By default, each test is run with a set of default parameters, but you can select custom values. The tests are based on OpenCL and Level Zero APIs. Some of them may use Intel-specific extensions.



### How many warmup iterations are run?
Each test case first runs warmup iterations, whose results are not included in the statistics. After an idle period the GPU frequency reaches its maximum only after tens of milliseconds of continuous work, so a fixed number of short iterations can end before the GPU is fully clocked. The warmup iterations are therefore repeated until both conditions are met: at least `--warmupIterations` iterations (default 10) have run, and at least `--warmupTime` milliseconds (default 50) have passed since the first warmup iteration finished, measured on the CPU. The measured iterations (`--iterations`) follow.

With `--warmupTime=0` the warmup runs exactly `--warmupIterations` iterations; with `--warmupIterations=0` no warmup runs. Some test cases ignore `--warmupTime`, for example those that use the iteration count before their loop starts, run their iterations in child processes, or submit GPU work without waiting for it. Some test cases also declare their own default `--iterations` and `--warmupIterations`, used when the option is not given on the command line.



### How is the CPU time of a test case measured?
The CPU time between the start and the end of a measurement is read from a monotonic clock with a nanosecond resolution. On Windows on x64 the clock of the operating system (QueryPerformanceCounter) ticks only every 100 ns, which is longer than many API calls take. When the CPU has an invariant time stamp counter, the benchmarks therefore read that counter directly and convert it to nanoseconds with a ratio calibrated against the clock of the operating system for 20 ms when the binary starts. Use `--useOsTimer` to measure with the clock of the operating system instead.



### How are the thread and process CPU time of a test case measured?
Some test cases also report the CPU time that the measuring thread and the whole process used during a measurement. On Linux it is read from the CPU-time clocks of the thread and of the process. On Windows GetThreadTimes and GetProcessTimes advance only when a scheduler tick (15.6 ms by default) charges a running thread, which is far longer than the measured calls. When the time stamp counter is used (see above), the benchmarks therefore read the cycle time of each thread of the process (QueryThreadCycleTime), which counts at the rate of that counter, and convert it with the same ratio. A thread created since the last scan of the threads of the process is counted by its scheduler ticks until the next scan finds it. With `--useOsTimer` only the scheduler ticks are used.



### How do I run all tests?
Select binary you want, for example memory_benchmark_ocl.exe and run it without any parameters.



### How do I run only XXX test?
Use the test filter. It will cause the program to only run benchmarks, whose name are specified. For example:
```
./memory_benchmark_ocl.exe --testFilter=ReadBuffer
./memory_benchmark_ocl.exe --testFilter="ReadBuffer"
./memory_benchmark_ocl.exe --testFilter="ReadBuffer WriteBuffer MapBuffer"
```



### How do I run only XXX, but only cases, where parameter YYY is equal to ZZZ?
Use the arg filter. It will cause the program to only run benchmarks, whose parameters match **all** of those specified. For example:
```
./memory_benchmark_ocl.exe --argFilter="useEvents=1"
./memory_benchmark_ocl.exe --testFilter="ReadBuffer" --argFilter="useEvents=1"
./memory_benchmark_ocl.exe --testFilter="ReadBuffer" --argFilter="useEvents=1 size=512MB"
```



### How do I run test XXX with custom parameters?
Run the benchmark with parameter --test specifying the name of the test followed by all parameters required by the test. For example:
```
.\memory_benchmark.exe --test=UsmSharedMigrateCpu --api=ocl --accessAllBytes=1 --size=128MB
```
For this you will have to know all the parameters for given test. There are two ways. The first one is to run the test with --help parameter and find your XXX test. All arguments for the test should be specified and described. The second (easier) way is to run the test with --dumpCommandLines argument, which will run the tests and print the ready to run command line arguments. For example
```
.\memory_benchmark.exe --dumpCommandLines --testFilter=XXX
```



### Can I import results to a spreadsheet easily?
Yes, run the benchmark with --csv parameter.



### What tests are supported?
Every benchmark binary can be run with --help parameter, which provides a short description for each test case. You can also check the documentation in [TESTS.md](TESTS.md).



### What does test XXX do?
Every benchmark binary can be run with --help parameter, which provides a short description for each test case. You can also check the documentation in [TESTS.md](TESTS.md).



### Why does CMake tell me, that Level Zero/OpenCL installation was not found?
No need to worry about it. CMake requires special config files, so it can discovoer installed libraries. Sometimes the files are not there, even if SDKs are installed correctly. For this reason the repository contains its own Level Zero SDK and OpenCL SDK (loader+headers), which makes it self-sufficient. If system-wide installation cannot be found, benchmarks are built using these SDKs and they are still functional.



### Why am I getting linker errors related to libze_loader.so?
You probably cloned the repository on Windows and copied the files over to Linux. Because of that symbolic links pointing to the Level Zero loader break and they are interpreted as raw files. Recommended way is to clone and build the repository on the same system. Or, if you don't care about LevelZero tests, you can disable them with `-DBUILD_L0=OFF` CMake argument.



### How can I compare the results of multiple runs?
The compute benchmarks can be used to measure the performance impact of various parameters: hardware, KMD, runtime flags, etc. One simple way to compare those results is to bring them side by side thanks to the CSV export and a CSV processor such as [csvkit](https://pypi.org/project/csvkit). First step is to run some benchmarks and collect results, in this case the mean value:
```
./api_overhead_benchmark_l0 --csv --noHeaders | csvcut -c TestCase,Mean > results-run1.csv
...
./api_overhead_benchmark_l0 --csv --noHeaders | csvcut -c TestCase,Mean > results-run2.csv
...
./api_overhead_benchmark_l0 --csv --noHeaders | csvcut -c TestCase,Mean > results-run3.csv
```
The results can now be joined into a single CSV file so that a new column is appended for each run, with the mean value for the benchmark on the row:
```
csvjoin -c TestCase results-run*.csv > results-combined.csv
```
