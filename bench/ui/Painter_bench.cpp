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

#include "support/Canvas.h"
#include "support/Fixtures.h"
#include "ttk/draw/Pixels.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Painter.h"

namespace {
class Sheet {
public:
    Sheet() : _canvas(1280, 800), _painter(_canvas.context(), _canvas.type(), BLRectI{0, 0, 1280, 800}) {}

    // Painting one damaged rectangle, with the context clipped to it as a frame does.
    explicit Sheet(const BLRectI &clip) : _canvas(1280, 800), _painter(_canvas.context(), _canvas.type(), clip) {
        _canvas.context().clip_to_rect(clip);
    }

    const ttk::Painter &painter() const { return _painter; }

    bench::Canvas &canvas() { return _canvas; }

    void flush() { _canvas.context().flush(BL_CONTEXT_FLUSH_SYNC); }

private:
    bench::Canvas _canvas;
    ttk::Painter _painter;
};

// Three rows across the middle of the paragraph's box, clear of the box the culled benchmarks draw.
constexpr BLRectI STRIP{0, 309, 1280, 3};

const std::string &prose() {
    static const std::string made = bench::Fixtures::paragraph(12);

    return made;
}

void Painter_fill(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().fill(BLRect{10, 10, 240, 42}, ttk::Theme::palette().surface);
    }

    sheet.flush();
}

BENCHMARK(Painter_fill);

void Painter_fill_culled(benchmark::State &state) {
    Sheet sheet(STRIP);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().fill(BLRect{10, 10, 240, 42}, ttk::Theme::palette().surface);
    }

    sheet.flush();
}

BENCHMARK(Painter_fill_culled);

void Painter_round(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().round(BLRect{10, 10, 240, 42}, ttk::Theme::radius, ttk::Theme::palette().surface);
    }

    sheet.flush();
}

BENCHMARK(Painter_round);

void Painter_outline(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().outline(BLRect{10, 10, 240, 42}, ttk::Theme::radius, 1.0, ttk::Theme::palette().border);
    }

    sheet.flush();
}

BENCHMARK(Painter_outline);

void Painter_outline_card(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().outline(BLRect{10, 10, 240, 180}, 8.0, 1.0, ttk::Theme::palette().border);
    }

    sheet.flush();
}

BENCHMARK(Painter_outline_card);

void Painter_outline_card_half(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().outline(BLRect{10.5, 10.5, 240, 180}, 8.0, 1.0, ttk::Theme::palette().border);
    }

    sheet.flush();
}

BENCHMARK(Painter_outline_card_half);

void Painter_outline_pill(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().outline(BLRect{10, 10.5, 64, 23}, 11.5, 1.0, ttk::Theme::palette().border);
    }

    sheet.flush();
}

BENCHMARK(Painter_outline_pill);

void Painter_circle(benchmark::State &state) {
    Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().circle(BLPoint{64, 64}, 9.0, ttk::Theme::palette().accent);
    }

    sheet.flush();
}

BENCHMARK(Painter_circle);

void Painter_needed(benchmark::State &state) {
    const Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(sheet.painter().needed(BLRect{10, 10, 240, 42}));
    }
}

BENCHMARK(Painter_needed);

void Painter_needed_culled(benchmark::State &state) {
    const Sheet sheet(STRIP);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(sheet.painter().needed(BLRect{10, 10, 240, 42}));
    }
}

BENCHMARK(Painter_needed_culled);

void Painter_width(benchmark::State &state) {
    const Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);
    const std::string run = "Ultra-Violence";

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(sheet.painter().width(font, run));
    }
}

BENCHMARK(Painter_width);

void Painter_elide(benchmark::State &state) {
    const Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);
    const std::string run = "/games/doom/addons/Eviternity II RC1.wad";

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(&sheet.painter().elide(font, run, 180.0));
    }
}

BENCHMARK(Painter_elide);

void Painter_text(benchmark::State &state) {
    Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);
    const std::string run = "Knee Deep in the Dead";

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().text(font, BLPoint{10, 10}, run, ttk::Theme::palette().text);
    }

    sheet.flush();
}

BENCHMARK(Painter_text);

// Measured, elided and drawn: what a row of a list costs.
void Painter_label(benchmark::State &state) {
    Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);
    const std::string run = "/games/doom/addons/Eviternity II RC1.wad";

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().label(font, BLRect{10, 10, 240, 24}, ttk::Align::Start, run, ttk::Theme::palette().text);
    }

    sheet.flush();
}

BENCHMARK(Painter_label);

void Painter_tracked(benchmark::State &state) {
    Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::semibold, ttk::Theme::fontTiny);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().tracked(font, BLPoint{10, 10}, "ENGINES", ttk::Theme::palette().muted, 1.2);
    }

    sheet.flush();
}

BENCHMARK(Painter_tracked);

void Painter_paragraph(benchmark::State &state) {
    Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(
                sheet.painter().paragraph(font, BLRect{10, 10, 420, 600}, prose(), ttk::Theme::palette().text));
    }

    sheet.flush();
}

BENCHMARK(Painter_paragraph);

void Painter_paragraph_strip(benchmark::State &state) {
    Sheet sheet(STRIP);

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(
                sheet.painter().paragraph(font, BLRect{10, 10, 420, 600}, prose(), ttk::Theme::palette().text));
    }

    sheet.flush();
}

BENCHMARK(Painter_paragraph_strip);

void Painter_wrap_height(benchmark::State &state) {
    const Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(sheet.painter().wrap_height(font, prose(), 420.0));
    }
}

BENCHMARK(Painter_wrap_height);

// A fold is cached, so this is what a caller that has asked before pays.
void Painter_fold_kept(benchmark::State &state) {
    Sheet sheet;

    ttk::Typeface &type = sheet.canvas().type();
    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(ttk::fold_spans(type, font, prose(), 420.0).size());
    }
}

BENCHMARK(Painter_fold_kept);

// The width is stepped, so every turn folds afresh.
void Painter_fold_spans(benchmark::State &state) {
    Sheet sheet;

    ttk::Typeface &type = sheet.canvas().type();
    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    double room = 300.0;

    for ([[maybe_unused]] const auto step : state) {
        room = room >= 520.0 ? 300.0 : room + 0.25;

        benchmark::DoNotOptimize(ttk::fold_spans(type, font, prose(), room).size());
    }
}

BENCHMARK(Painter_fold_spans);

void Painter_push_pop(benchmark::State &state) {
    const Sheet sheet;

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().push(BLRect{10, 10, 400, 400});
        sheet.painter().pop();
    }
}

BENCHMARK(Painter_push_pop);

// A panel as the controls draw one: fill, border and a heading.
void Painter_panel(benchmark::State &state) {
    Sheet sheet;

    const BLFont &font = sheet.painter().font(ttk::Typeface::semibold, ttk::Theme::fontMedium);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().round(BLRect{10, 10, 560, 180}, ttk::Theme::radius, ttk::Theme::palette().surface);
        sheet.painter().outline(BLRect{10, 10, 560, 180}, ttk::Theme::radius, 1.0, ttk::Theme::palette().border);
        sheet.painter().label(
                font, BLRect{26, 22, 300, 24}, ttk::Align::Start, "Multiplayer", ttk::Theme::palette().text);
    }

    sheet.flush();
}

BENCHMARK(Painter_panel);

// The display scaled by the benchmark argument, in percent, while alive.
class Scaled {
public:
    Scaled(Sheet &sheet, const benchmark::State &state) {
        const double scale = static_cast<double>(state.range(0)) / 100.0;

        ttk::Pixels::set_scale(scale);
        sheet.canvas().context().scale(scale);
    }

    ~Scaled() { ttk::Pixels::set_scale(1.0); }

    Scaled(const Scaled &) = delete;
    Scaled &operator=(const Scaled &) = delete;
    Scaled(Scaled &&) = delete;
    Scaled &operator=(Scaled &&) = delete;
};

void Painter_scaled_fill(benchmark::State &state) {
    Sheet sheet;
    const Scaled scaled(sheet, state);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().fill(BLRect{10, 10, 240, 42}, ttk::Theme::palette().surface);
    }

    sheet.flush();
}

BENCHMARK(Painter_scaled_fill)->Arg(150)->Arg(200);

void Painter_scaled_round(benchmark::State &state) {
    Sheet sheet;
    const Scaled scaled(sheet, state);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().round(BLRect{10, 10, 240, 42}, ttk::Theme::radius, ttk::Theme::palette().surface);
    }

    sheet.flush();
}

BENCHMARK(Painter_scaled_round)->Arg(150)->Arg(200);

void Painter_scaled_outline_card(benchmark::State &state) {
    Sheet sheet;
    const Scaled scaled(sheet, state);

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().outline(BLRect{10, 10, 240, 180}, 8.0, 1.0, ttk::Theme::palette().border);
    }

    sheet.flush();
}

BENCHMARK(Painter_scaled_outline_card)->Arg(150)->Arg(200);

void Painter_scaled_label(benchmark::State &state) {
    Sheet sheet;
    const Scaled scaled(sheet, state);

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);
    const std::string run = "/games/doom/addons/Eviternity II RC1.wad";

    for ([[maybe_unused]] const auto step : state) {
        sheet.painter().label(font, BLRect{10, 10, 240, 24}, ttk::Align::Start, run, ttk::Theme::palette().text);
    }

    sheet.flush();
}

BENCHMARK(Painter_scaled_label)->Arg(150)->Arg(200);

void Painter_scaled_paragraph(benchmark::State &state) {
    Sheet sheet;
    const Scaled scaled(sheet, state);

    const BLFont &font = sheet.painter().font(ttk::Typeface::regular, ttk::Theme::fontBody);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(
                sheet.painter().paragraph(font, BLRect{10, 10, 420, 300}, prose(), ttk::Theme::palette().text));
    }

    sheet.flush();
}

BENCHMARK(Painter_scaled_paragraph)->Arg(150)->Arg(200);
}
