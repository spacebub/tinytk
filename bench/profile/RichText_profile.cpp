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
#include <exception>
#include <fstream>
#include <iterator>
#include <memory>
#include <print>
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
namespace {

int run(const int argc, char *argv[]) {
    bench::Sandbox::enter();

    if (!bench::fonts_loaded()) {
        std::println(stderr, "No system face could be loaded.");
        return 1;
    }

    const int rounds = argc > 1 ? static_cast<int>(std::strtol(argv[1], nullptr, 10)) : 50;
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

        for (int width = 400; width <= 1200; width += 40) {
            view->natural_height(canvas.type(), width);
        }

        fold += since(start);
        start = Clock::now();

        for (int step = 0; (step * 48.0) + scroller->box().h < scroller->reach(); ++step) {
            scroller->scroll_to(step * 48.0);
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
            std::println(stderr, "The document copied as nothing.");
            return 1;
        }
    }

    std::println("rounds {}, {} scroll frames, {:.1f} px tall", rounds, frames, scroller->reach());
    std::println("parse  {:8.3f} ms a round", parse / rounds);
    std::println("open   {:8.3f} ms a round", open / rounds);
    std::println("fold   {:8.3f} ms a round, 21 widths", fold / rounds);
    std::println("scroll {:8.3f} ms a round, {:.3f} ms a frame", scroll / rounds, scroll / static_cast<double>(frames));
    std::println("select {:8.3f} ms a round", select / rounds);

    return 0;
}

}

int main(int argc, char *argv[]) {
    try {
        return run(argc, argv);
    } catch (const std::exception &trouble) {
        // NOLINTNEXTLINE(cert-err33-c,modernize-use-std-print): std::println can throw here of all places.
        std::fprintf(stderr, "ttk_rich_profile stopped: %s\n", trouble.what());
    } catch (...) {
        // NOLINTNEXTLINE(cert-err33-c,modernize-use-std-print)
        std::fputs("ttk_rich_profile stopped: something that gave no account of itself\n", stderr);
    }

    return 1;
}
