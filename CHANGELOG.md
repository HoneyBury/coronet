# Changelog

All notable changes to **coronet** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Initial project scaffold with CMake build system.
- Module layout: `base`, `log`, `net`, `event`, `timer`, `tcp`, `coro`.
- GoogleTest-based unit test harness.
- Google Benchmark-based micro-benchmark harness.
- GitHub Actions CI covering GCC 11/12/13 and Clang 15/16/17 on Linux.
- Sanitizer jobs (ASan, TSan, UBSan), coverage (lcov + Codecov), clang-tidy, CodeQL.
- Doxygen documentation workflow.
- Echo server / echo client examples.

[Unreleased]: https://github.com/your-org/coronet/compare/HEAD...HEAD
