# Changelog

## Unreleased

### Compatibility

- `celero::Run` returns `int` instead of `void`, and `CELERO_MAIN` returns that value from `main`. Code that calls `celero::Run` and ignores the result still compiles, but binaries built against 2.11.1 headers must be rebuilt to link the shared library.
- A benchmark executable now exits with a nonzero status when an experiment fails or throws (2), a selected group has no baseline (2), or a `_TEST` baseline target is missed (3). Pipelines that run benchmark executables and previously relied on status 0 must handle these values.

### Features

- `celero::ExitCode` names the exit status values. `--failOnSlower` adds status 4 when an experiment is statistically slower than its baseline.
- `--json <file|->` writes schema version 1 JSON results: raw sample totals, per-iteration quantiles, RAM statistics, user-defined measurements, a baseline comparison with a verdict, and the run environment. `--label` records a caller-supplied label in that document.
- Each experiment is compared with its baseline on time per iteration: a bootstrap confidence interval on the ratio of medians and a Mann-Whitney U p-value give a `faster`, `slower`, or `indistinguishable` verdict. `--alpha` sets the significance level and `--seed` the bootstrap seed.
- `ExperimentResult::getRunTimeSamples()` returns every recorded sample. The new `celero/Comparison.h` exposes `Quantile`, `PerIterationSamples`, `MannWhitneyPValue`, `BootstrapRatioOfMedians`, `IsTargetMissed`, and `Compare`.

### Fixes

- User-defined measurement columns declared only by non-baseline experiments were missing from the console and CSV tables, and a group without a baseline crashed `celero::Run`.
- CSV rows wrote user-defined measurement values by position, so a row whose measurements differed from the first row's was misaligned. Values are now written under their column names, and the columns are in sorted order.

## 2.11.1

### Build

- Celero now targets C++14 (#180). The library and experiments compile as C++14, and `target_compile_features` requires dependents to use at least C++14. A consumer that asks for a newer standard keeps it. The test binary stays on C++17 because GoogleTest 1.18 requires it.

### Dependencies

- Refresh the vcpkg baseline (#181, #182, #183, #184, #186, #187, #188) to `bbce5bf199a8c7d91822219515cb6c937ad98e39`. Resolved ports are unchanged: gtest 1.18.0, vcpkg-cmake 2026-11-09, and vcpkg-cmake-config 2026-07-21.
