// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

#include "support/Canvas.h"
#include "support/Fixtures.h"
#include "support/Sandbox.h"
#include "ttk/toolkit/Markdown.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/RichText.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/layout/Scroll.h"

// Runs every stage of showing a document a fixed number of times, for a profiler to sample.
// Usage: ttk_rich_profile [rounds] [file.md]
int main(int argc, char **argv) {
    bench::Sandbox::enter();

    if (!bench::fonts_loaded()) {
        std::fputs("No system face could be loaded.\n", stderr);
        return 1;
    }

    const int rounds = argc > 1 ? std::atoi(argv[1]) : 50;
    std::string source;

    if (argc > 2) {
        std::ifstream file(argv[2], std::ios::binary);

        source.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    } else {
        source = bench::Fixtures::markdown(200);
    }

    using Clock = std::chrono::steady_clock;
    double parse = 0.0;
    double open = 0.0;
    double fold = 0.0;
    double scroll = 0.0;
    double select = 0.0;
    size_t frames = 0;

    const auto since = [](const Clock::time_point start) {
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    };

    bench::Canvas canvas(1280, 800);
    auto held = std::make_unique<ttk::Scroll>();
    auto *view = static_cast<ttk::TextView *>(held->hold(std::make_unique<ttk::TextView>()));
    ttk::Scroll *scroller = bench::mount(canvas, std::move(held), 760.0, 640.0);

    view->face(ttk::Typeface::regular, ttk::Theme::fontBody);

    for (int round = 0; round < rounds; ++round) {
        Clock::time_point start = Clock::now();

        ttk::RichText text = ttk::Markdown::parse(source);

        parse += since(start);
        start = Clock::now();

        view->set_rich(std::move(text));
        canvas.ui().relayout();
        canvas.frame();
        open += since(start);
        start = Clock::now();

        for (double width = 400.0; width <= 1200.0; width += 40.0) {
            view->natural_height(canvas.type(), width);
        }

        fold += since(start);
        start = Clock::now();

        for (double offset = 0.0; offset + scroller->box().h < scroller->reach(); offset += 48.0) {
            scroller->scroll_to(offset);
            canvas.frame();
            ++frames;
        }

        scroller->scroll_to(0.0);
        scroll += since(start);
        start = Clock::now();

        view->select_all();
        canvas.frame();

        const std::string copied = view->selection();

        view->clear_selection();
        select += since(start);

        if (copied.empty()) {
            std::fputs("The document copied as nothing.\n", stderr);
            return 1;
        }
    }

    std::printf("rounds %d, %zu scroll frames, %.1f px tall\n", rounds, frames, scroller->reach());
    std::printf("parse  %8.3f ms a round\n", parse / rounds);
    std::printf("open   %8.3f ms a round\n", open / rounds);
    std::printf("fold   %8.3f ms a round, 21 widths\n", fold / rounds);
    std::printf("scroll %8.3f ms a round, %.3f ms a frame\n", scroll / rounds, scroll / static_cast<double>(frames));
    std::printf("select %8.3f ms a round\n", select / rounds);

    return 0;
}
