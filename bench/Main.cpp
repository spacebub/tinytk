// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cstdio>
#include <cstring>
#include <exception>
#include <print>
#include <string>
#include <vector>

#include <benchmark/benchmark.h>

#include "support/Canvas.h"
#include "support/Sandbox.h"
#include "ttk/system/Paths.h"

namespace {

int run(int argc, char *argv[]) {
    bench::Sandbox::enter();

    ttk::Paths::set_application("tinytk-bench");

    if (argc > 0) {
        ttk::Paths::set_executable(argv[0]);
    }

    if (!bench::fonts_loaded()) {
        std::println(stderr, "No system face could be loaded, and the interface benchmarks need one.");

        return 1;
    }

    // The caches these share are warm in a running interface and cold in the first
    // iteration here. Warming them is what makes a number the same alone as in the run.
    std::vector<char *> args(argv, argv + argc);
    bool warmup = false;

    for (const char *arg : args) {
        warmup = warmup || std::strstr(arg, "--benchmark_min_warmup_time") != nullptr;
    }

    std::string held = "--benchmark_min_warmup_time=0.3";

    if (!warmup) {
        args.push_back(held.data());
    }

    argc = static_cast<int>(args.size());
    argv = args.data();

    benchmark::Initialize(&argc, argv);

    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }

    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();

    bench::Sandbox::leave();

    return 0;
}

}

int main(int argc, char *argv[]) {
    try {
        return run(argc, argv);
    } catch (const std::exception &trouble) {
        // NOLINTNEXTLINE(cert-err33-c,modernize-use-std-print): std::println can throw here of all places.
        std::fprintf(stderr, "ttk_bench stopped: %s\n", trouble.what());
    } catch (...) {
        // NOLINTNEXTLINE(cert-err33-c,modernize-use-std-print)
        std::fputs("ttk_bench stopped: something that gave no account of itself\n", stderr);
    }

    return 1;
}
