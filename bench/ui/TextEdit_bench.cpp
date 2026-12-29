// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <benchmark/benchmark.h>

#include "support/Canvas.h"
#include "support/Fixtures.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/controls/TextEdit.h"

namespace {
std::string lines_of(const int lines) {
    std::string out;

    for (const std::string &line : bench::Fixtures::lines(lines)) {
        out += line;
        out += '\n';
    }

    return out;
}

// Text set whole: split into lines and measured.
void TextEdit_set_text(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);
    const std::string text = lines_of(count);

    for ([[maybe_unused]] const auto step : state) {
        edit->set_text(text);
    }

    state.SetItemsProcessed(state.iterations() * count);
}

BENCHMARK(TextEdit_set_text)->Arg(200)->Arg(2000);

// A screenful painted again, as the caret blinking asks for twice a second.
// With line numbers and wrapping on, then off.
void TextEdit_paint(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);

    edit->numbered(state.range(0) != 0)->wrapped(state.range(0) != 0);
    edit->set_text(lines_of(2000));
    bench::paint_once(canvas, *edit);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(bench::paint_once(canvas, *edit));
    }
}

BENCHMARK(TextEdit_paint)->Arg(1)->Arg(0);

// Every line broken to the width again, as a resize asks for.
void TextEdit_rewrap(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);

    edit->set_text(lines_of(2000));

    for ([[maybe_unused]] const auto step : state) {
        edit->wrapped(true);
        edit->wrapped(false);
    }
}

BENCHMARK(TextEdit_rewrap);

// A character typed and the frame that shows it: one line changes, the rest of
// the screen is as it was.
void TextEdit_type(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);

    edit->set_text(lines_of(2000));
    canvas.full();

    for ([[maybe_unused]] const auto step : state) {
        edit->wrote("x");
        benchmark::DoNotOptimize(canvas.frame());
    }
}

BENCHMARK(TextEdit_type);

// A focused, numbered editor's caret blinking, each frame one toggle of it and nothing else.
void TextEdit_caret_blink(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);

    edit->numbered();
    edit->set_text(lines_of(200));
    canvas.ui().focus(edit);
    canvas.full();

    double now = 0.0;

    for ([[maybe_unused]] const auto step : state) {
        now += 0.6;

        benchmark::DoNotOptimize(canvas.frame_at(now));
    }
}

BENCHMARK(TextEdit_caret_blink);

// A thin strip across a screenful of numbered rows, as a scroll or a caret leaves behind.
void TextEdit_paint_strip(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 800.0);

    edit->numbered();
    edit->set_text(lines_of(2000));
    canvas.full();

    for ([[maybe_unused]] const auto step : state) {
        canvas.ui().damage(BLRect{0.0, 400.0, 960.0, 3.0});

        benchmark::DoNotOptimize(canvas.frame());
    }
}

BENCHMARK(TextEdit_paint_strip);

// Six runs a line in three colours, at offsets worked out before, as a highlighter that keeps what it found does.
class Highlighter final : public ttk::TextEdit::Decorator {
public:
    std::size_t changes = 0;

    void changed(std::size_t /*line*/) override { ++changes; }

    void inks(std::size_t /*line*/, const std::string_view text, std::vector<ttk::TextEdit::Ink> &out) override {
        const ttk::Theme::Palette &palette = ttk::Theme::palette();
        const BLRgba32 tones[] = {palette.accent, palette.warning, palette.success};

        for (std::size_t at = 0; at < 6 && at * 10 < text.size(); ++at) {
            out.push_back(ttk::TextEdit::Ink{
                    .from = at * 10,
                    .to = std::min(text.size(), (at * 10) + 6),
                    .tone = tones[at % 3],
            });
        }
    }
};

double page_height(const bench::Canvas &canvas, const int rows) {
    const BLFont &font = canvas.type().at(ttk::Typeface::mono, ttk::Theme::fontSmall);

    return (rows * std::ceil(canvas.type().line_height(font) + 4.0)) + 16.0;
}

// A page of 60 rows painted whole, plain and then with six coloured runs on every line.
void TextEdit_paint_page(benchmark::State &state) {
    bench::Canvas canvas(1280, 1400);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, page_height(canvas, 60));
    Highlighter highlighter;

    edit->numbered();
    edit->set_text(lines_of(2000));

    if (state.range(0) != 0) {
        edit->decorate(&highlighter);
    }

    bench::paint_once(canvas, *edit);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(bench::paint_once(canvas, *edit));
    }

    edit->decorate(nullptr);
}

BENCHMARK(TextEdit_paint_page)->Arg(0)->Arg(1);

// A character typed at the start of 50 000 lines, where every line after it moves, and the frame that shows it.
// Plain and decorated.
void TextEdit_type_long(benchmark::State &state) {
    bench::Canvas canvas(1280, 800);
    ttk::TextEdit *edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);
    Highlighter highlighter;

    edit->numbered();
    edit->set_text(lines_of(50000));

    if (state.range(0) != 0) {
        edit->decorate(&highlighter);
    }

    canvas.full();

    for ([[maybe_unused]] const auto step : state) {
        edit->wrote("x");
        benchmark::DoNotOptimize(canvas.frame());
    }

    edit->decorate(nullptr);
}

BENCHMARK(TextEdit_type_long)->Arg(0)->Arg(1);

// An editor of 2000 numbered lines with focus, plain or decorated, for what a person does in one.
struct Desk {
    bench::Canvas canvas{1280, 800};
    Highlighter highlighter;
    ttk::TextEdit *edit = nullptr;
    std::size_t painted = 0;
    std::size_t frames = 0;

    explicit Desk(const bool decorated) {
        edit = bench::mount(canvas, std::make_unique<ttk::TextEdit>(), 960.0, 640.0);
        edit->numbered();
        edit->set_text(lines_of(2000));

        if (decorated) {
            edit->decorate(&highlighter);
        }

        canvas.ui().focus(edit);
        canvas.full();
    }

    void frame() {
        painted += canvas.frame();
        ++frames;
    }

    void report(benchmark::State &state) const {
        state.SetItemsProcessed(static_cast<int64_t>(frames));
        state.counters["px_per_frame"] = static_cast<double>(painted) / static_cast<double>(frames);
    }
};

// Sixteen notches of the wheel down and back up, a frame each.
void TextEdit_wheel(benchmark::State &state) {
    Desk desk(state.range(0) != 0);

    for ([[maybe_unused]] const auto step : state) {
        for (int notch = 0; notch < 32; ++notch) {
            desk.canvas.ui().wheel(notch < 16 ? -1.0 : 1.0, 400.0, 300.0);
            desk.frame();
        }
    }

    desk.report(state);
}

BENCHMARK(TextEdit_wheel)->Arg(0)->Arg(1);

// The bar dragged down a pixel a frame, and back.
void TextEdit_drag_bar(benchmark::State &state) {
    Desk desk(false);
    ttk::Root &root = desk.canvas.ui();

    root.motion(954.0, 12.0);
    root.press(ttk::Pointer{.x = 954.0, .y = 12.0});

    for ([[maybe_unused]] const auto step : state) {
        for (int at = 0; at < 32; ++at) {
            root.motion(954.0, 12.0 + (at < 16 ? at : 32 - at));
            desk.frame();
        }
    }

    desk.report(state);
}

BENCHMARK(TextEdit_drag_bar);

// A selection dragged down a screenful, a few pixels a frame.
void TextEdit_drag_select(benchmark::State &state) {
    Desk desk(state.range(0) != 0);
    ttk::Root &root = desk.canvas.ui();

    for ([[maybe_unused]] const auto step : state) {
        root.motion(200.0, 20.0);
        root.press(ttk::Pointer{.x = 200.0, .y = 20.0});

        for (int at = 0; at < 64; ++at) {
            root.motion(200.0 + at, 20.0 + (at * 9.0));
            desk.frame();
        }

        root.release(ttk::Pointer{.x = 264.0, .y = 587.0});
    }

    desk.report(state);
}

BENCHMARK(TextEdit_drag_select)->Arg(0)->Arg(1);

// The caret walked down past the bottom of the view, so each step scrolls a row, and back to the top.
void TextEdit_caret_scroll(benchmark::State &state) {
    Desk desk(false);

    for ([[maybe_unused]] const auto step : state) {
        for (int at = 0; at < 128; ++at) {
            desk.canvas.ui().key(ttk::Key{.code = at < 64 ? ttk::Code::Down : ttk::Code::Up});
            desk.frame();
        }
    }

    desk.report(state);
}

BENCHMARK(TextEdit_caret_scroll);

// A line broken near the top of the view and joined again, which moves every row below it.
void TextEdit_break_line(benchmark::State &state) {
    Desk desk(state.range(0) != 0);

    desk.edit->go_to(4);
    desk.frame();

    for ([[maybe_unused]] const auto step : state) {
        desk.canvas.ui().key(ttk::Key{.code = ttk::Code::Return});
        desk.frame();
        desk.canvas.ui().key(ttk::Key{.code = ttk::Code::Backspace});
        desk.frame();
    }

    desk.report(state);
}

BENCHMARK(TextEdit_break_line)->Arg(0)->Arg(1);

// A letter typed and rubbed out near the top of a coloured view.
void TextEdit_type_decorated(benchmark::State &state) {
    Desk desk(true);

    desk.edit->go_to(4);
    desk.frame();

    for ([[maybe_unused]] const auto step : state) {
        desk.canvas.ui().wrote("x");
        desk.frame();
        desk.canvas.ui().key(ttk::Key{.code = ttk::Code::Backspace});
        desk.frame();
    }

    desk.report(state);
}

BENCHMARK(TextEdit_type_decorated);
}
