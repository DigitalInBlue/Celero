# Agent-Facing Results and Verdicts Implementation Plan

**Goal:** A Celero benchmark executable reports, in a process exit status and a versioned JSON document, whether every experiment ran, whether each declared baseline target was met, and whether each experiment is statistically faster than, slower than, or indistinguishable from its baseline, with the per-iteration sample distribution and the run environment that produced it.

**Scope:** (1) Exit status from `celero::Run` and `CELERO_MAIN`. (2) Retention of raw per-sample run times in `ExperimentResult`, with quantiles. (3) A baseline comparison: bootstrap confidence interval on the ratio of per-iteration medians, Mann-Whitney U test, and a categorical verdict. (4) `--json <file|->` output, schema version 1, including an environment block. (5) README and CHANGELOG updates.
Non-goals: hardware performance counters; allocation counting; complexity fitting; `--compare` against a prior JSON file; machine-readable `--list`; time budgets; CPU pinning; exception message capture in results (`RunAndCatchExc` in `src/Exceptions.cpp:234` returns only `std::pair<bool, uint64_t>`); recording the benchmark executable's compiler flags or source revision beyond a caller-supplied label; the version bump and SBOM regeneration (release step); changing `getBaselineMeasurement()`, the console table, the CSV table, the archive, or JUnit output.

**Codebase evidence:**
- `src/Celero.cpp`, `celero::Run(int, char**)`: returns `void`. An unknown `-g` group prints to `std::cerr` and returns. Output files are fed through `celero::AddExperimentResultCompleteFunction` (`include/celero/Callbacks.h:38`).
- `include/celero/Celero.h:105-110`: `CELERO_MAIN` calls `celero::Run` and returns `0` unconditionally.
- `include/celero/CommandLine.h:690,696`: `parse_check` calls `exit(0)` for `--help` and `exit(1)` on a parse error. `CommandLine.h:531-541` consumes the next argument as an option value without rejecting a leading `-`, so `--json -` parses. `add(name, short_name = 0, ...)` (`:362,371`) allows long-only options. Existing long names are camelCase (`outputTable`, `catchExceptions`).
- `include/celero/Statistics.h:40-230`: streaming moments plus min and max only; no sample storage.
- `src/ExperimentResult.cpp:33-62,126-160`: `Impl` holds `Statistics<int64_t> statsTime`. `addRunTimeSample(uint64_t)` is called once per sample with the total microseconds for `getProblemSpaceIterations()` iterations (`src/Executor.cpp`, `ExecuteProblemSpace`). `getUsPerCall()` is the minimum divided by iterations. `getBaselineMeasurement()` is the ratio of those minimums; it returns `-1.0` when the experiment has no baseline result.
- `src/Executor.cpp`, `AdjustSampleAndIterationSize`: calibrates iterations per result, so a baseline and an experiment can use different iteration counts for the same problem-space value. Samples default to 30 when 0.
- `src/Experiment.cpp:280`: `getResultSize()` creates a default result when none exists. Enumerating results through `Experiment` therefore fabricates entries.
- `src/JUnit.cpp:93,125`: the target rule is `getBaselineTarget() > 0.0 && getBaselineMeasurement() > getBaselineTarget()`.
- `src/Timer.cpp`: `CachePerformanceFrequency(bool quiet)` returns timer resolution in microseconds and prints it to `std::cout` unless `quiet`.
- `src/Print.cpp` (19 writes), `src/Celero.cpp` (8), `src/Timer.cpp` (1) and `src/Exceptions.cpp:247` write human output to `std::cout`.
- `CMakeLists.txt:146` `PROJECT(celero VERSION 2.11.1)`; `vcpkg.json` declares the same version and only `gtest`. No version define exists in `include/` or `src/`. Sources are listed explicitly at `CMakeLists.txt:194-244`; tests at `test/CMakeLists.txt` `target_sources`.
- The library builds at language standard 14 (CHANGELOG 2.11.1); the test binary at 17 (`test/CMakeLists.txt`).
- `test/Executor.test.cpp:34-43`, `SyntheticCostFixture`: overrides `run()` to return deterministic times. `test/Celero.test.cpp`: `RunCelero` helper drives `celero::Run` with `-g`.

**Decisions and invariants:**
1. *Exit status.* `CELERO_EXPORT int Run(int argc, char** argv)`. `CELERO_MAIN` returns its value. Codes, with the lowest nonzero code winning when several apply:
   - `0`: every selected experiment completed, and no declared target was missed.
   - `1`: usage error. This covers `parse_check` (unchanged) and an unknown `-g` group.
   - `2`: execution failure. This covers any result with `getFailure() == true` and any selected group without a baseline. The no-baseline case is detected in `Run` from `Benchmark::getBaseline() == nullptr`, because `executor::Run(std::shared_ptr<Experiment>)` records no result for it.
   - `3`: a declared target was missed, using the JUnit rule verbatim.
   - `4`: only with `--failOnSlower`, at least one comparison verdict is `slower`.
   - `--list` and `--help` return `0`.
   - The statistical verdict never gates code `3`; the target rule stays the ratio of minimums, so JUnit and the exit status agree.
   - Reason: a baseline is often the slow reference, so `slower` cannot be a default failure.
2. *Status accounting* lives in a function-local accumulator registered with `AddExperimentResultCompleteFunction` inside `Run`, so it sees exactly the results the executor produced. Callbacks accumulate across repeated `Run` calls in one process (`src/Callbacks.cpp`), so the accumulator is reset at the start of each `Run` and owned by `Run`, not captured by a lambda that outlives it.
3. *Samples.* `ExperimentResult::Impl` gains `std::vector<int64_t> runTimeSamples`, appended in `addRunTimeSample`. `CELERO_EXPORT const std::vector<int64_t>& getRunTimeSamples() const` exposes the totals in microseconds, one per recorded sample, in execution order. The warm-up pass is not recorded, matching `statsTime`. `getTimeStatistics()` is unchanged.
4. *Per-iteration normalization.* All quantiles and comparisons use `sample / getProblemSpaceIterations()` as `double` microseconds per iteration. Comparing raw totals across different calibrated iteration counts is incorrect.
5. *Quantile definition:* linear interpolation between order statistics (Hyndman-Fan type 7), the default in common statistical packages. Reported quantiles are p05, p25, p50 (median), p75 and p95, plus IQR = p75 - p25.
6. *Comparison module.* New `include/celero/Comparison.h` and `src/Comparison.cpp`, exported free functions in namespace `celero::comparison`:
   - `double Quantile(std::vector<double> values, double q)`
   - `double MannWhitneyPValue(const std::vector<double>& a, const std::vector<double>& b)`: two-sided, normal approximation, continuity correction and tie correction. It returns `1.0` when the tie-corrected variance is 0.
   - `ConfidenceInterval BootstrapRatioOfMedians(const std::vector<double>& experiment, const std::vector<double>& baseline, uint64_t resamples, double confidence, uint64_t seed)`: percentile method. Each resample draws indices from `std::mt19937_64` output reduced modulo n. Standard-library distributions are not used, because their output differs across library implementations; this keeps results identical across CI platforms for a given seed.
   - `ComparisonResult Compare(const ExperimentResult& experiment, const ComparisonOptions& options)`: finds the baseline result through `getExperiment()->getBenchmark()->getBaseline()->getResultByValue(getProblemSpaceValue())`.
   - Fixed parameters: 2000 resamples, 95 % confidence. Defaults: `alpha = 0.05`, `seed = 0`. `--alpha` and `--seed` override them. All four values are echoed in the JSON `options` block.
7. *Verdict*, a string enumeration evaluated in this order:
   - `baseline`: the result is the baseline.
   - `failed`: either result has `getFailure()`.
   - `no-baseline`: no baseline result exists for the problem-space value.
   - `insufficient-samples`: either side has fewer than 5 samples.
   - `unmeasurable`: either median is 0, meaning the timer resolution is too coarse.
   - `faster`: p < alpha and the CI high bound < 1.
   - `slower`: p < alpha and the CI low bound > 1.
   - `indistinguishable`: otherwise.
   - The ratio is experiment median / baseline median, so a value below 1 is faster.
8. *JSON writer.* New `include/celero/JsonResults.h` and `src/JsonResults.cpp`, exported `void WriteJsonResults(std::ostream&, const std::vector<std::shared_ptr<ExperimentResult>>&, const RunEnvironment&, const comparison::ComparisonOptions&, int exitCode)`. It is a hand-written writer with no new dependency. The stream is imbued with `std::locale::classic()`. Doubles use `max_digits10` precision. Non-finite values are written as `null`. Strings escape `"`, `\`, and control characters below 0x20 as `\uXXXX`. The document is written once, after execution. A run that terminates abnormally produces no JSON; this matches the JUnit writer's save-on-completion behavior.
9. *`--json -`.* For the duration of `Run`, `std::cout.rdbuf()` is redirected to `std::cerr.rdbuf()`, and the JSON is written to the saved original stdout buffer. The buffer is restored on every return path through a scope guard. This keeps stdout pure JSON, including output written by user benchmark code, without editing the 28 existing `std::cout` writes.
10. *Environment block (`RunEnvironment`), restricted to what the library knows:*
    - `celeroVersion`: from a new private compile definition `CELERO_VERSION_STRING="${PROJECT_VERSION}"` on the `celero` target.
    - `os` and `architecture`: from compile-time platform macros.
    - `cpuModel`: CPUID brand string on x86 and x64, otherwise `"unknown"`.
    - `logicalProcessors`: `std::thread::hardware_concurrency()`.
    - `timerResolutionUs`: `CachePerformanceFrequency(true)`.
    - `celeroBuildType`: the library's `NDEBUG`.
    - `benchmarkBuildType`: `CELERO_MAIN` passes `CELERO_BENCHMARK_BUILD_TYPE`, a macro in `Celero.h` that expands to `"Release"` or `"Debug"` from `NDEBUG` in the benchmark's own translation unit, through an overload `CELERO_EXPORT int Run(int argc, char** argv, const char* benchmarkBuildType)`. The two-argument overload records `"unknown"`.
    - `timestampUtc`: ISO 8601.
    - `label`: the `--label` value, for a caller-supplied revision or tag.
11. *Invariants.*
    - Console table, CSV table, archive and JUnit output are byte-identical to the current behavior for the same measurements.
    - `getBaselineMeasurement()` semantics are unchanged; the JSON names it `ratioOfMinimums` and the new statistic `ratioOfMedians`.
    - No new vcpkg dependency.
    - The library stays at language standard 14.

**JSON schema version 1:**
```
{ "schemaVersion": 1, "celeroVersion": str, "exitCode": int,
  "environment": { "os", "architecture", "cpuModel", "logicalProcessors", "timerResolutionUs",
                   "celeroBuildType", "benchmarkBuildType", "timestampUtc", "label" },
  "options": { "alpha", "confidence", "bootstrapResamples", "seed", "failOnSlower" },
  "results": [ { "group", "experiment", "isBaseline", "problemSpaceValue", "problemSpaceValueScale",
                 "samples", "iterations", "threads", "complete", "failure",
                 "timeUnit": "us",
                 "sampleTotalsUs": [int...],
                 "perIterationUs": { "min", "p05", "p25", "median", "p75", "p95", "max", "mean", "stddev", "iqr" },
                 "ramBytes": { "min", "mean", "max" },
                 "userDefined": { "<field>": number },
                 "baseline": { "target": number|null, "ratioOfMinimums": number|null, "targetMet": bool|null,
                               "ratioOfMedians": number|null, "ciLow": number|null, "ciHigh": number|null,
                               "pValue": number|null, "verdict": str } } ],
  "summary": { "results", "failures", "targetsMissed", "faster", "slower", "indistinguishable", "otherVerdicts" } }
```

**Acceptance:**
- A1: A group whose experiment throws, run with `-g`, returns `2`, and the JSON shows `"failure": true` and `"verdict": "failed"`.
- A2: An experiment registered with `BENCHMARK_TEST` whose synthetic per-iteration time is 2x the baseline's, with target 1.5, returns `3`, and the JUnit file reports the same miss.
- A3: The same 2x-slower experiment without a target returns `0` and has verdict `slower`; with `--failOnSlower` it returns `4`.
- A4: A synthetic experiment at 0.5x the baseline has verdict `faster`, with `ciHigh < 1` and `pValue < 0.05`.
- A5: Experiment and baseline drawn from the same deterministic per-sample sequence give verdict `indistinguishable`.
- A6: The baseline is calibrated to different iterations than the experiment, at equal true per-iteration cost. The verdict is `indistinguishable`, not `faster` or `slower`. This distinguishes the per-iteration normalization decision.
- A7: `--json -` writes a stdout stream that parses as a single JSON document, while the console table appears on stderr.
- A8: `-g UnknownGroup` returns `1`; a group without a baseline returns `2`; `--list` returns `0`.
- A9: The same seed on the same inputs produces identical `ciLow` and `ciHigh` across two runs.
- A10: With no `--json` and no `--failOnSlower`, a run that previously succeeded returns `0`, and its console and CSV output are unchanged.

**Last updated:** 2026-12-05

## Execution

Commands use `<build>` for a CMake build tree configured with `-DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DCELERO_ENABLE_TESTS=ON`. The test command is `<build>/Debug/celero-test.exe` run from `<build>` (`ctest` finds no tests unless `CELERO_ENABLE_AUTO_RUN_TESTS` is ON). Each Verify step also runs the full suite, which must keep passing.

- [x] **1. Exit status and run-level error accounting**
  - Change: `include/celero/Celero.h`: `int Run(int, char**)`, the three-argument overload from decision 10 (it may record the build type now and emit it in task 5), the `CELERO_BENCHMARK_BUILD_TYPE` macro, and `CELERO_MAIN` returning `celero::Run(argc, argv, CELERO_BENCHMARK_BUILD_TYPE)`. `src/Celero.cpp`: the status accumulator (decisions 1-2), with an unknown group returning `1` and a selected group without a baseline counted as `2`. Exit code `4` is wired in task 4.
  - Verify: new tests in `test/Celero.test.cpp` using `RunCelero` (returning `int`) for A1 (exit code only), A2 (exit code), A8 and A10 (exit code). `cmake --build <build> --config Debug` then `<build>/Debug/celero-test.exe --gtest_filter=Celero.*` passes. The executables under `experiments/` still compile with `-DCELERO_ENABLE_EXPERIMENTS=ON`.
- [x] **2. Raw sample retention and quantiles**
  - Change: `src/ExperimentResult.cpp` and `include/celero/ExperimentResult.h`: `getRunTimeSamples()` (decision 3). New `include/celero/Comparison.h` and `src/Comparison.cpp` containing `Quantile` (decision 5). Add both files to `CMakeLists.txt:194-244` and a new `test/Comparison.test.cpp` to `test/CMakeLists.txt`.
  - Verify: `ExperimentResult` test: three `addRunTimeSample` calls are returned in order. `Quantile` tests:
    - `{1,2,3,4}` at q = 0.5 gives 2.5, and at q = 0.25 gives 1.75.
    - A single element returns that element for any q.
    - An empty input throws `std::invalid_argument`.
  - Dependencies: none.
- [x] **3. Statistical comparison**
  - Change: `src/Comparison.cpp`: `MannWhitneyPValue`, `BootstrapRatioOfMedians`, `ComparisonOptions`, `ComparisonResult` and `Compare` with the verdict order of decision 7.
  - Verify: `test/Comparison.test.cpp`:
    - `MannWhitneyPValue({1,2,3,4,5},{6,7,8,9,10})` is within 1e-3 of 0.0122.
    - Identical constant inputs return 1.0.
    - Constant 100 versus constant 200 gives a bootstrap ratio CI of exactly [2, 2].
    - Repeated calls with the same seed give identical intervals (A9), and `ciLow <= ratio <= ciHigh` holds.
    - Each verdict branch of decision 7 is covered by a direct test.
    - A6 is covered with two `ExperimentResult`s of different iteration counts.
  - Dependencies: 2.
- [x] **4. Command-line options and verdict-driven status**
  - Change: `src/Celero.cpp`: add `--json`, `--label`, `--alpha` (double), `--seed` (`uint64_t`) and `--failOnSlower` (flag), all long-only. Evaluate `Compare` for each completed non-baseline result in the accumulator, and apply exit code `4` (decision 1).
  - Verify: A3 and A4 as `Celero.*` tests using synthetic fixtures modeled on `SyntheticCostFixture`. `--alpha 0` with the A4 fixture yields `indistinguishable`.
  - Dependencies: 1, 3.
- [x] **5. JSON writer and environment block**
  - Change: new `include/celero/JsonResults.h` and `src/JsonResults.cpp` (decisions 8 and 10), added to `CMakeLists.txt`. `target_compile_definitions(celero PRIVATE CELERO_VERSION_STRING="${PROJECT_VERSION}")` in `CMakeLists.txt`. `src/Celero.cpp`: collect results in the accumulator, write the document after execution, and apply the stdout redirection for `-` (decision 9) with restore on every return.
  - Verify: `test/JsonResults.test.cpp` writes to a `std::stringstream`. It checks string escaping of a group name containing a quote, a backslash and `\n`; that NaN is written as `null`; and that a decimal point appears under a non-classic global locale where one is installed (the test skips otherwise). A1 and A5 assertions run on the JSON written to a temporary file. For A7, build with `-DCELERO_ENABLE_EXPERIMENTS=ON` and run the `CeleroDemo-Simple` executable (`experiments/DemoSimple/CMakeLists.txt`) as `CeleroDemo-Simple --json - 1> out.json 2> out.txt` manually; `out.json` parses with any JSON parser, and `out.txt` contains the console table.
  - Dependencies: 4.
- [x] **6. Documentation**
  - Change: `README.md` "Command Line" (line 57): the new options, the exit status table, and a "Machine-Readable Results" section with schema version 1 and the verdict definitions. `CHANGELOG.md`: an "Unreleased" section listing the `Run` return-type change under a compatibility heading.
  - Verify: manual review; every option in `src/Celero.cpp` `args.add` appears in the README.
  - Dependencies: 5.

## Risks and approvals

- **Approved 2026-12-05: ABI change.** Changing the exported `celero::Run` from `void` to `int` breaks binary compatibility with consumers built against 2.11.1 headers that link the shared library. Callers ignoring the value still compile unchanged. This warrants 2.12.0, and the version bump requires regenerating the committed SBOMs, as in commit `a833063`. That release step is out of scope here.
- **Approved 2026-12-05: nonzero exit status by default.** Pipelines that run benchmark executables will begin failing with `2` or `3` on failed experiments or missed targets. No opt-out flag is added. The repository's own CI needs none: `.github/workflows/cmake-multi-platform.yml` compiles the experiment executables (`-DCELERO_ENABLE_EXPERIMENTS=ON`) but never runs them, and its `ctest` steps run only `celero-test`, whose exit status comes from GoogleTest. If a later change adds a CI step that runs an experiment executable, that step must expect the new codes.
- Exit code `1` is shared by `parse_check` (`exit(1)` inside the parser) and the unknown-group path, so the two usage errors are indistinguishable by code. This is accepted.
- The normal approximation for Mann-Whitney is weak below roughly 8 samples per side; the threshold of 5 is permissive. The default of 30 samples is well above it.
- Integer-microsecond samples produce heavy ties for sub-microsecond work at low iteration counts. Tie correction handles the test statistic, but such results may legitimately report `indistinguishable` or `unmeasurable`.
- The bootstrap interval and p-value capture within-run sampling variability only. Baseline and experiment samples are collected in separate sequential blocks. In two invocations of `CeleroExperiment-SimpleComparison`, the ratio of medians for `Compare3` moved from 1.39 to 1.05, far outside either run's interval. Machine-state drift therefore produces confident verdicts. The README tells readers to confirm a verdict across repeated runs. Interleaving baseline and experiment samples would address this, but it changes the executor's ordering and is not planned here.
- The Debug banner at the top of `Run` (`#ifdef _DEBUG`) reflects the library's build, not the benchmark's. `benchmarkBuildType` in the JSON is the accurate field, and the banner is left unchanged.

## Deviations recorded during execution

- Task 1: the three-argument `Run` overload and `CELERO_BENCHMARK_BUILD_TYPE` were added in task 5, where they are first consumed.
- Task 4: `--json` and `--label` were added in task 5 with the writer that reads them.
- Task 5: `WriteJsonResults` takes the precomputed comparisons and the `failOnSlower` flag, so `Run` computes each comparison once for both the exit status and the document. It throws `std::invalid_argument` when the two vectors differ in size.
- Task 5: `comparison::IsTargetMissed` now holds the target rule shared by the exit status and the JSON summary. `src/JUnit.cpp` applied the same expression inline until 2026-12-13, when the JUnit report began to use `IsTargetMissed` as well.
- Task 5: an unknown `-g` group with `--json` writes a document with `"exitCode": 1` and empty `results`. A JSON file that cannot be opened returns `1` before any benchmark runs.
- Task 5: with `--list` and `--json -`, the list is printed to stdout and no JSON is written; machine-readable listing remains a non-goal.
- Task 5: the A2 JUnit cross-check runs as a unit test of `IsTargetMissed`, not through `celero::Run -j`. Each `Run` call registers its output callbacks permanently (`src/Celero.cpp`, `AddExperimentResultCompleteFunction`). After a `-j` run, `JUnit` keeps every later result in the process and dereferences each result's raw `Experiment*` on every save. Experiments destroyed later, as in `test/Executor.test.cpp`, then cause use-after-free. This is pre-existing and recorded as a follow-up.
  - Resolved 2026-12-13: built-in outputs are active only during the `celero::Run` call that selects them, and the JUnit report stores copies of its values. A2 now runs through `celero::Run -j` in `Celero.RunWritesJUnitFailureForMissedBaselineTarget` (`test/Celero.test.cpp`), which checks exit status 3, one suite with 2 tests, 1 failure and 0 errors, the `TwiceAsSlow` performance-objective failure, and `"targetsMissed": 1` in the JSON. `Celero.RunWritesJUnitWithoutFailuresWhenBaselineTargetIsMet` and `Celero.RunWritesJUnitErrorRatherThanTargetFailureForThrowingExperiment` cover the met target and the execution error. The `IsTargetMissed` unit tests remain.
- Task 5: the bootstrap computes resample medians with `std::nth_element`, the same value as `Quantile(values, 0.5)`, because full sorts dominated runtime at 10,000 samples per result.
- Task 5, A7: verified with `CeleroExperiment-SimpleComparison` instead of `CeleroDemo-Simple`, whose `Complex4` experiment runs 600 samples of 20,000,000 iterations. stdout parsed as one JSON document, the console table was on stderr, and `benchmarkBuildType` was `Debug`.
- Decision 2: the accumulator is a process-wide singleton (`RunStatus` in `src/Celero.cpp`) whose callback is registered once on first use and reset at the start of each `Run`, not an object owned by `Run`. The callback list cannot unregister, so a callback must outlive every run. Since 2026-12-13 the same callback also dispatches to the CSV, archive, and JUnit outputs, and an `ActiveRun` guard limits it to the `Run` call in progress and releases the retained results when that call returns or throws.
- Decision 9: only `std::cout` is redirected. Benchmark output through `printf` or another path to file descriptor 1 still reaches stdout; the README says so. Console colours on non-Windows hosts are written through `std::cout` (`src/Console.cpp`) and are redirected.
- Verification beyond the per-task checks:
  - Release and Debug builds on MSVC each pass all 125 tests.
  - GCC 13.3 and Clang 18.1 in WSL Ubuntu 24.04 compile every `src/*.cpp` with `-std=c++14 -Wall -Werror`, including the `<cpuid.h>` and `gmtime_r` branches.
  - The test sources were not compiled on Linux, because GoogleTest headers are not installed there.
  - The SBOM self-test, regeneration and comparison report "Committed SBOMs are current."

## Follow-up

- Resolved 2026-12-13: `celero::Run` registered its CSV, archive and JUnit callbacks on every call and never removed them, and `JUnit` retained results that hold raw `Experiment*` pointers. The outputs now share the single `RunStatus` callback, are active only during the selecting run, and `JUnit` stores value records.
- Comparison cost is linear in resamples times samples per result. A Debug build spent about 6 s on four experiments of 10,000 samples each. A `--resamples` option would bound it.

## Execution handoff

Follow the tasks in order and run each check before marking the task complete. Record each deviation in this file. When repository evidence invalidates a key assumption, revise the plan before continuing.
