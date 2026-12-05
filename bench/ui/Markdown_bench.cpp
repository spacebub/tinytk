// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <string>

#include <benchmark/benchmark.h>

#include "support/Fixtures.h"
#include "ttk/toolkit/Markdown.h"

namespace {
// Source read into rich text: md4c and the blocks built from what it reports.
void Markdown_parse(benchmark::State &state) {
    const std::string source = bench::Fixtures::markdown(static_cast<int>(state.range(0)));

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(ttk::Markdown::parse(source));
    }

    state.SetBytesProcessed(state.iterations() * static_cast<int64_t>(source.size()));
}

BENCHMARK(Markdown_parse)->Arg(4)->Arg(64)->Unit(benchmark::kMicrosecond);
}
