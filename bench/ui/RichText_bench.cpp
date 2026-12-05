// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <memory>
#include <string>

#include <benchmark/benchmark.h>

#include "support/Canvas.h"
#include "support/Fixtures.h"
#include "ttk/draw/Theme.h"
#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/RichText.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace {
const ttk::RichText &document(const int sections) {
    static const ttk::RichText small = bench::Fixtures::rich(4);
    static const ttk::RichText large = bench::Fixtures::rich(64);

    return sections <= 4 ? small : large;
}

// A readme in a scroller, as an application shows one.
struct Reader {
    bench::Canvas canvas{1280, 800};
    ttk::Scroll *scroll = nullptr;
    ttk::TextView *view = nullptr;

    explicit Reader(const int sections) {
        auto held = std::make_unique<ttk::Scroll>();

        view = static_cast<ttk::TextView *>(held->hold(std::make_unique<ttk::TextView>()));
        view->face(ttk::Typeface::regular, ttk::Theme::fontBody);
        view->set_rich(document(sections));
        scroll = bench::mount(canvas, std::move(held), 760.0, 640.0);
        canvas.frame();
    }
};

// A document given to the view and shown: copied in, laid out and painted.
void RichText_open(benchmark::State &state) {
    Reader reader(static_cast<int>(state.range(0)));

    for ([[maybe_unused]] const auto step : state) {
        reader.view->set_rich(document(static_cast<int>(state.range(0))));
        reader.canvas.ui().relayout();
        benchmark::DoNotOptimize(reader.canvas.frame());
    }
}

BENCHMARK(RichText_open)->Arg(4)->Arg(64)->Unit(benchmark::kMicrosecond);

// Layout alone, at a new width each time, as a window resize asks for.
void RichText_fold(benchmark::State &state) {
    const Reader reader(static_cast<int>(state.range(0)));
    ttk::Typeface &type = reader.canvas.type();
    double width = 700.0;

    for ([[maybe_unused]] const auto step : state) {
        width = width == 700.0 ? 701.0 : 700.0;
        benchmark::DoNotOptimize(reader.view->natural_height(type, width));
    }

    state.SetItemsProcessed(state.iterations() * state.range(0));
}

BENCHMARK(RichText_fold)->Arg(4)->Arg(64)->Unit(benchmark::kMicrosecond);

// The same screenful painted again.
void RichText_frame(benchmark::State &state) {
    Reader reader(64);

    for ([[maybe_unused]] const auto step : state) {
        reader.scroll->invalidate();
        benchmark::DoNotOptimize(reader.canvas.frame());
    }
}

BENCHMARK(RichText_frame)->Unit(benchmark::kMicrosecond);

// Scrolled a notch a frame, from the top to the bottom and back to the top.
void RichText_scroll(benchmark::State &state) {
    Reader reader(64);
    double offset = 0.0;

    for ([[maybe_unused]] const auto step : state) {
        offset = offset + reader.scroll->box().h >= reader.scroll->reach() ? 0.0 : offset + 48.0;
        reader.scroll->scroll_to(offset);
        benchmark::DoNotOptimize(reader.canvas.frame());
    }
}

BENCHMARK(RichText_scroll)->Unit(benchmark::kMicrosecond);

// A drag over a screenful, painted, then copied.
void RichText_select(benchmark::State &state) {
    Reader reader(64);
    const BLRect box = reader.scroll->box();
    ttk::Root &root = reader.canvas.ui();

    for ([[maybe_unused]] const auto step : state) {
        root.motion(box.x + 20.0, box.y + 20.0);
        root.press(ttk::Pointer{.x = box.x + 20.0, .y = box.y + 20.0});
        root.motion(box.x + 500.0, box.y + box.h - 20.0);
        root.release(ttk::Pointer{.x = box.x + 500.0, .y = box.y + box.h - 20.0});
        benchmark::DoNotOptimize(reader.canvas.frame());
        benchmark::DoNotOptimize(reader.view->selection());
    }
}

BENCHMARK(RichText_select)->Unit(benchmark::kMicrosecond);

// A press lands on a word of the first paragraph, at one of two places so the caret moves each time.
void RichText_press(benchmark::State &state) {
    const Reader reader(64);
    const BLRect box = reader.scroll->box();
    double x = box.x + 150.0;

    for ([[maybe_unused]] const auto step : state) {
        x = x == box.x + 150.0 ? box.x + 450.0 : box.x + 150.0;
        benchmark::DoNotOptimize(reader.view->press(ttk::Pointer{.x = x, .y = box.y + 60.0}));
    }
}

BENCHMARK(RichText_press);
}
