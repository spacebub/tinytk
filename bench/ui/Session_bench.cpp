// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <benchmark/benchmark.h>

#include "support/Canvas.h"
#include "support/Fixtures.h"
#include "ttk/dialogs/ConfirmDialog.h"
#include "ttk/dialogs/DialogLayer.h"
#include "ttk/dialogs/PromptDialog.h"
#include "ttk/draw/Glyphs.h"
#include "ttk/draw/Theme.h"
#include "ttk/notices/Notice.h"
#include "ttk/notices/Toasts.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/controls/Button.h"
#include "ttk/toolkit/controls/Card.h"
#include "ttk/toolkit/controls/Check.h"
#include "ttk/toolkit/controls/Chip.h"
#include "ttk/toolkit/controls/Fact.h"
#include "ttk/toolkit/controls/Field.h"
#include "ttk/toolkit/controls/GlyphButton.h"
#include "ttk/toolkit/controls/Label.h"
#include "ttk/toolkit/controls/MultistateSwitch.h"
#include "ttk/toolkit/controls/Pill.h"
#include "ttk/toolkit/controls/Select.h"
#include "ttk/toolkit/controls/Spinner.h"
#include "ttk/toolkit/controls/StatusIndicator.h"
#include "ttk/toolkit/controls/Stepper.h"
#include "ttk/toolkit/controls/TabStrip.h"
#include "ttk/toolkit/controls/TextBox.h"
#include "ttk/toolkit/controls/TextEdit.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/controls/Toggle.h"
#include "ttk/toolkit/layout/Box.h"
#include "ttk/toolkit/layout/CardGrid.h"
#include "ttk/toolkit/layout/Collapsible.h"
#include "ttk/toolkit/layout/Pair.h"
#include "ttk/toolkit/layout/Panel.h"
#include "ttk/toolkit/layout/Picture.h"
#include "ttk/toolkit/layout/Rule.h"
#include "ttk/toolkit/layout/Scroll.h"
#include "ttk/toolkit/layout/Spacer.h"
#include "ttk/toolkit/layout/Wrap.h"
#include "ttk/toolkit/overlays/Menu.h"
#include "ttk/toolkit/overlays/Tips.h"
#include "ttk/util/Format.h"

namespace {
constexpr int WIDE = 1280;
constexpr int TALL = 800;

enum class Action : std::uint8_t {
    Open,
    Copy,
    Remove,
};

struct Session {
    bench::Canvas canvas{WIDE, TALL};

    ttk::Scroll *scroll = nullptr;
    ttk::Box *page = nullptr;
    ttk::DialogLayer *dialogs = nullptr;
    ttk::Toasts *toasts = nullptr;
    ttk::Tips *tips = nullptr;
    ttk::Select *select = nullptr;
    ttk::TextBox *box = nullptr;
    ttk::TextEdit *edit = nullptr;
    ttk::Label *anchor = nullptr;
    std::vector<ttk::Widget *> clickable;
    ttk::Widget *menu = nullptr;

    Session() { build(); }

    ttk::Root &root() { return canvas.ui(); }

    [[nodiscard]] ttk::Box *entry(const std::string &name) const {
        ttk::Box *made = page->append(ttk::Box::row());

        made->spacing(ttk::Theme::gap)->cross(ttk::Box::Place::Centre);
        made->append(std::make_unique<ttk::Label>(name))
                ->font(ttk::Theme::palette().headingWeight, ttk::Theme::fontSmall)
                ->tone(&ttk::Theme::Palette::muted)
                ->fixedWidth = 180.0;

        return made;
    }

    void build() {
        ttk::Box *window = root().content()->append(ttk::Box::column());
        ttk::Box *bar = window->append(ttk::Box::row());

        bar->pad(ttk::Theme::pad, 0.0)->spacing(ttk::Theme::gap)->cross(ttk::Box::Place::Centre);
        bar->fixedHeight = ttk::Theme::barHeight;
        bar->append(std::make_unique<ttk::Label>("Session"))
                ->font(ttk::Theme::palette().headingWeight, ttk::Theme::fontTitle);
        bar->append(std::make_unique<ttk::Spacer>());

        auto *shade = bar->append(std::make_unique<ttk::MultistateSwitch>([](int) {}));

        shade->set_options(
                {{.value = 0, .label = "System"}, {.value = 1, .label = "Light"}, {.value = 2, .label = "Dark"}});
        shade->set_current(0);
        clickable.push_back(shade);
        clickable.push_back(
                bar->append(std::make_unique<ttk::GlyphButton>(ttk::Glyphs::Glyph::Cog, [] {}))->size(34.0));
        window->append(std::make_unique<ttk::Rule>());

        scroll = window->append(std::make_unique<ttk::Scroll>());
        scroll->stretch = 1.0;

        auto column = ttk::Box::column();

        page = column.get();
        page->pad(ttk::Theme::pad)->spacing(ttk::Theme::gap);
        scroll->hold(std::move(column));

        controls();
        layouts();

        dialogs = root().layer(ttk::Root::DIALOGS)->append(std::make_unique<ttk::DialogLayer>());
        toasts = root().layer(ttk::Root::NOTICES)->append(std::make_unique<ttk::Toasts>([](int) {}));
        tips = root().layer(ttk::Root::TIPS)->append(std::make_unique<ttk::Tips>());

        root().relayout();
        canvas.settle();
        canvas.full();
    }

    void controls() {
        auto *button = entry("Button")->append(std::make_unique<ttk::Button>("Default", [] {}));

        button->glyph(ttk::Glyphs::Glyph::Play)->tooltip("Busy for a second, then the next kind");
        clickable.push_back(button);

        ttk::Label *label = entry("Label")->append(std::make_unique<ttk::Label>(bench::Fixtures::paragraph(3)));

        label->wrap();
        label->stretch = 1.0;
        label->hint = "A wrapped paragraph";

        entry("Pill")->append(std::make_unique<ttk::Pill>("Accent"))->hint = "A badge";
        entry("Chip")->append(std::make_unique<ttk::Chip>("1.4.2", "A version, said in full when rested on"));
        entry("Fact")
                ->append(std::make_unique<ttk::Fact>("Location", "/home/user/.local/share/session"))
                ->path()
                ->on_click("Open the location", [] {});

        auto *status = entry("Status")->append(std::make_unique<ttk::StatusIndicator>());

        status->set(ttk::StatusIndicator::Status::Running, "Running");
        entry("Spinner")->append(std::make_unique<ttk::Spinner>())->hint = "Something under way";

        auto *field = entry("Field")->append(std::make_unique<ttk::Field>("Address", [](const std::string &) {}));

        field->stretch = 1.0;
        field->prefix("https://")
                ->placeholder("example.org")
                ->badge("Empty", ttk::Pill::Kind::Muted)
                ->note("The badge follows what is typed.")
                ->icon(ttk::Glyphs::Glyph::Folder, "Browse", [] {});

        box = entry("Text box")->append(std::make_unique<ttk::TextBox>([](const std::string &) {}));
        box->placeholder("A bare line of input");
        box->stretch = 1.0;

        select = entry("Select")->append(
                std::make_unique<ttk::Select>("Choice", [this](const int index) { select->set_current(index); }));
        select->stretch = 1.0;

        std::vector<std::string> options;

        options.reserve(24);

        for (int at = 0; at < 24; ++at) {
            options.push_back("Option " + std::to_string(at) + " "
                              + bench::Fixtures::words(2, static_cast<unsigned>(at)));
        }

        select->set_options(options);
        select->placeholder("Nothing picked")->clearable();
        clickable.push_back(select);

        auto *stepper = entry("Stepper")->append(std::make_unique<ttk::Stepper>("Count", [](int) {}));

        stepper->range(1, 32)->clearable(0, "Auto");
        stepper->set_value(4);
        clickable.push_back(stepper);

        auto *toggle = entry("Toggle")->append(std::make_unique<ttk::Toggle>("Off", [](bool) {}));

        clickable.push_back(toggle);

        auto *check = entry("Check")->append(std::make_unique<ttk::Check>([](bool) {}));

        clickable.push_back(check);

        ttk::TabStrip *tabs = entry("Tab strip")->append(std::make_unique<ttk::TabStrip>([](int) {}));

        tabs->set_tabs({{.label = "First"}, {.label = "Second", .badge = true}, {.label = "Third"}});
        tabs->set_current(0);
        clickable.push_back(tabs);
    }

    void layouts() {
        auto view = std::make_unique<ttk::TextView>();

        view->face(ttk::Typeface::mono, ttk::Theme::fontSmall);
        view->set_rows(bench::Fixtures::lines(40));
        view->fixedHeight = 180.0;
        entry("Text view")->append(std::move(view))->stretch = 1.0;

        auto made = std::make_unique<ttk::TextEdit>();

        made->set_text(bench::Fixtures::paragraph(40));
        made->fixedHeight = 200.0;
        edit = entry("Text edit")->append(std::move(made));
        edit->stretch = 1.0;

        ttk::Pair *pair = entry("Pair")->append(std::make_unique<ttk::Pair>(240.0));

        pair->stretch = 1.0;
        pair->spacing(ttk::Theme::gap);
        pair->append(std::make_unique<ttk::Label>(bench::Fixtures::paragraph(2)))
                ->font(400, ttk::Theme::fontSmall)
                ->wrap();
        pair->append(std::make_unique<ttk::Label>(bench::Fixtures::paragraph(2)))
                ->font(400, ttk::Theme::fontSmall)
                ->wrap();

        ttk::Wrap *wrap = entry("Wrap")->append(std::make_unique<ttk::Wrap>());

        wrap->stretch = 1.0;
        wrap->spacing(ttk::Theme::gap, 6.0);

        for (int at = 0; at < 24; ++at) {
            wrap->append(std::make_unique<ttk::Label>(bench::Fixtures::words(1, static_cast<unsigned>(at))))
                    ->font(400, ttk::Theme::fontSmall);
        }

        BLImage sheet(640, 34, BL_FORMAT_PRGB32);

        {
            BLContext context(sheet);

            context.clear_all();

            for (int at = 1; at < 18; ++at) {
                ttk::Glyphs::draw(context,
                                  static_cast<ttk::Glyphs::Glyph>(at),
                                  BLPoint{(at * 34.0) + 4.0, 4.0},
                                  1.6F,
                                  ttk::Theme::palette().text);
            }
        }

        ttk::Picture *picture = entry("Picture")->append(std::make_unique<ttk::Picture>(sheet));

        picture->fixedWidth = sheet.width();
        picture->fixedHeight = sheet.height();

        ttk::CardGrid *grid = entry("Card grid")
                                      ->append(std::make_unique<ttk::CardGrid>(ttk::ReorderGrid::Metrics{
                                              .bleed = 0.0,
                                              .gutter = 16.0,
                                              .top = 0.0,
                                              .narrowest = 250.0,
                                              .row_height = 152.0,
                                              .step = 8.0,
                                      }));

        grid->stretch = 1.0;

        for (int at = 0; at < 9; ++at) {
            ttk::Card *card = grid->add(std::make_unique<ttk::Card>());

            card->title = "Card " + std::to_string(at + 1);
            card->subtitle = bench::Fixtures::words(5, static_cast<unsigned>(at));
            card->told = at == 2 ? "Something went wrong here" : "Ready";
            card->trouble = at == 2;
            card->working = at == 4;
            card->progress = 0.4;
            card->draggable = true;
            card->tags = {
                    {
                            .text = at % 2 == 0 ? "even" : "odd",
                            .kind = at % 2 == 0 ? ttk::Pill::Kind::Success : ttk::Pill::Kind::Muted,
                            .dot = at % 2 == 0,
                            .hint = "A badge on the card",
                    },
            };
            clickable.push_back(card);
        }

        auto *panel = entry("Collapsible")->append(std::make_unique<ttk::CollapsiblePanel>("Folds away", [](bool) {}));

        panel->stretch = 1.0;
        panel->set_open(true);
        panel->body()->pad(ttk::Theme::gap)->spacing(6.0);
        panel->body()
                ->append(std::make_unique<ttk::Label>(bench::Fixtures::paragraph(2)))
                ->font(400, ttk::Theme::fontSmall)
                ->wrap();

        anchor = entry("Menu")->append(std::make_unique<ttk::Label>("Open a menu under this line"));
        anchor->tone(&ttk::Theme::Palette::accent)->on_click([] {});
    }

    // Centres of what the pointer visits, in window coordinates, after the scroll has settled.
    [[nodiscard]] std::vector<BLPoint> stops() const {
        std::vector<BLPoint> out;

        for (const ttk::Widget *one : clickable) {
            const BLRect at = one->box();

            if (at.y + at.h > 0.0 && at.y < TALL) {
                out.emplace_back(at.x + (at.w / 2.0), at.y + (at.h / 2.0));
            }
        }

        return out;
    }

    void open_menu() {
        const std::vector<ttk::Menu::Row> rows = {
                ttk::Menu::item(Action::Open, "Open", ttk::Glyphs::Glyph::Folder),
                ttk::Menu::item(Action::Copy, "Copy", ttk::Glyphs::Glyph::Copy, false, true),
                ttk::Menu::rule(),
                ttk::Menu::item(Action::Remove, "Remove", ttk::Glyphs::Glyph::Trash, true),
        };

        const double tall = ttk::Menu::height_of(rows);

        menu = root().layer(ttk::Root::POPUPS)->add(std::make_unique<ttk::Menu>(rows, [](int) {}));
        menu->place(BLRect{200.0, 200.0, ttk::Menu::WIDTH, tall}, root().type());
        root().set_dismiss(
                [this] {
                    root().layer(ttk::Root::POPUPS)->erase(menu);
                    menu = nullptr;
                },
                anchor);
    }

    std::size_t painted = 0;
    std::size_t frames = 0;

    void tick() { count(canvas.frame_at(canvas.tick())); }

    void count(const std::size_t pixels) {
        painted += pixels;
        ++frames;
    }

    void report(benchmark::State &state) const {
        state.counters["px_per_frame"] = frames > 0 ? static_cast<double>(painted) / static_cast<double>(frames) : 0.0;
    }
};

void click(ttk::Root &root, const BLPoint at) {
    root.motion(at.x, at.y);
    root.press(ttk::Pointer{.x = at.x, .y = at.y});
    root.release(ttk::Pointer{.x = at.x, .y = at.y});
}

void Session_build(benchmark::State &state) {
    for ([[maybe_unused]] const auto step : state) {
        Session made;

        benchmark::DoNotOptimize(&made);
    }
}

BENCHMARK(Session_build)->Unit(benchmark::kMicrosecond);

void Session_full_frame(benchmark::State &state) {
    Session made;

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(made.canvas.full());
    }
}

BENCHMARK(Session_full_frame)->Unit(benchmark::kMicrosecond);

// The pointer zigzags over the whole window, a report every few pixels as a mouse sends them.
void Session_hover_sweep(benchmark::State &state) {
    Session made;
    std::vector<BLPoint> path;

    for (int y = 10; y < TALL; y += 37) {
        for (int x = 0; x < WIDE; x += 12) {
            path.emplace_back(static_cast<double>((y / 37) % 2 == 0 ? x : WIDE - x), static_cast<double>(y));
        }
    }

    for ([[maybe_unused]] const auto step : state) {
        for (const BLPoint at : path) {
            made.root().motion(at.x, at.y);
            made.tick();
        }
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(path.size()));

    made.report(state);
}

BENCHMARK(Session_hover_sweep)->Unit(benchmark::kMillisecond);

// Down the page a notch a frame and back up, with the glide frames between. Bare, then under the standard
// layers, which must not stop the scroll moving pixels.
void Session_wheel_scroll(benchmark::State &state) {
    Session made;
    int frames = 0;

    if (state.range(0) == 0) {
        for (size_t at = 0; at < ttk::Root::LAYERS; ++at) {
            made.root().layer(at)->clear();
        }
    }

    for ([[maybe_unused]] const auto step : state) {
        for (const double way : {-1.0, 1.0}) {
            for (int notch = 0; notch < 16; ++notch) {
                made.root().wheel(way, 640.0, 400.0);

                for (int glide = 0; glide < 4; ++glide) {
                    made.tick();
                    ++frames;
                }
            }

            for (int rest = 0; rest < 60 && made.root().busy(); ++rest) {
                made.tick();
                ++frames;
            }
        }
    }

    state.SetItemsProcessed(frames);

    made.report(state);
}

BENCHMARK(Session_wheel_scroll)->Arg(0)->Arg(1)->Unit(benchmark::kMillisecond);

void Session_tab_cycle(benchmark::State &state) {
    Session made;
    int presses = 0;

    for ([[maybe_unused]] const auto step : state) {
        for (int at = 0; at < 40; ++at) {
            made.root().focus_next(at >= 20);
            made.tick();
            ++presses;
        }
    }

    state.SetItemsProcessed(presses);

    made.report(state);
}

BENCHMARK(Session_tab_cycle)->Unit(benchmark::kMicrosecond);

// A word typed into a line and rubbed out again, a frame per key.
void Session_type_line(benchmark::State &state) {
    Session made;
    const std::string word = "launch-options ";

    made.root().focus(made.box);
    made.tick();

    for ([[maybe_unused]] const auto step : state) {
        for (const char letter : word) {
            made.root().wrote(std::string(1, letter));
            made.tick();
        }

        for (size_t at = 0; at < word.size(); ++at) {
            made.root().key(ttk::Key{.code = ttk::Code::Backspace});
            made.tick();
        }
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(word.size() * 2));

    made.report(state);
}

BENCHMARK(Session_type_line)->Unit(benchmark::kMicrosecond);

// Typing, moving and selecting inside the editor on the page.
void Session_type_editor(benchmark::State &state) {
    Session made;

    made.root().focus(made.edit);
    made.tick();

    for ([[maybe_unused]] const auto step : state) {
        for (int at = 0; at < 12; ++at) {
            made.root().wrote("word ");
            made.tick();
        }

        made.root().key(ttk::Key{.code = ttk::Code::Return});
        made.tick();

        for (const int code : {ttk::Code::Up, ttk::Code::Up, ttk::Code::End, ttk::Code::Down, ttk::Code::Home}) {
            made.root().key(ttk::Key{.code = code, .shift = true});
            made.tick();
        }

        for (int at = 0; at < 61; ++at) {
            made.root().key(ttk::Key{.code = ttk::Code::Backspace});
        }

        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_type_editor)->Unit(benchmark::kMicrosecond);

// One letter typed and rubbed out at the start of a line far wider than the view.
void Session_type_wide_line(benchmark::State &state) {
    Session made;

    made.edit->set_text(bench::Fixtures::paragraph(40));
    made.tick();
    made.scroll->scroll_to(made.scroll->offset() + made.edit->box().y - 120.0);
    made.root().focus(made.edit);
    made.edit->go_to(0);
    made.tick();

    for ([[maybe_unused]] const auto step : state) {
        made.root().wrote("x");
        made.tick();
        made.root().key(ttk::Key{.code = ttk::Code::Backspace});
        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_type_wide_line)->Unit(benchmark::kMicrosecond);

// Every control in view pressed and released, a frame after each.
void Session_click_controls(benchmark::State &state) {
    Session made;
    const std::vector<BLPoint> stops = made.stops();

    for ([[maybe_unused]] const auto step : state) {
        for (const BLPoint at : stops) {
            click(made.root(), at);
            made.tick();

            if (made.root().has_dismiss()) {
                made.root().dismiss();
                made.tick();
            }
        }
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(stops.size()));

    made.report(state);
}

BENCHMARK(Session_click_controls)->Unit(benchmark::kMicrosecond);

// The select opened, its list walked by the pointer and the keys, then dismissed.
void Session_select_popup(benchmark::State &state) {
    Session made;

    made.scroll->scroll_to(0.0);
    made.tick();

    const BLRect at = made.select->box();
    const BLPoint middle{at.x + (at.w / 2.0), at.y + (at.h / 2.0)};

    for ([[maybe_unused]] const auto step : state) {
        click(made.root(), middle);
        made.tick();

        for (int row = 0; row < 12; ++row) {
            made.root().motion(middle.x, at.y + at.h + 8.0 + (row * 28.0));
            made.tick();
        }

        for (int row = 0; row < 6; ++row) {
            made.root().key(ttk::Key{.code = ttk::Code::Down});
            made.tick();
        }

        made.root().key(ttk::Key{.code = ttk::Code::Escape});

        if (made.root().has_dismiss()) {
            made.root().dismiss();
        }

        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_select_popup)->Unit(benchmark::kMicrosecond);

void Session_menu(benchmark::State &state) {
    Session made;

    for ([[maybe_unused]] const auto step : state) {
        made.open_menu();
        made.tick();

        for (int row = 0; row < 8; ++row) {
            made.root().motion(260.0, 206.0 + (row * 14.0));
            made.tick();
        }

        made.root().dismiss();
        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_menu)->Unit(benchmark::kMicrosecond);

// A wrapped label and a button whose texts change size, which moves what is under and beside them.
void Session_status_text(benchmark::State &state) {
    Session made;
    ttk::Box *row = made.entry("Status text");
    ttk::Label *label = row->append(std::make_unique<ttk::Label>("Ready"));
    ttk::Button *button = row->append(std::make_unique<ttk::Button>("Run", [] {}));

    label->wrap();
    label->stretch = 1.0;
    made.root().relayout();
    made.tick();
    made.scroll->scroll_to(made.scroll->reach());
    made.tick();

    const std::string longer = bench::Fixtures::paragraph(6);

    for ([[maybe_unused]] const auto step : state) {
        label->set_text(longer);
        made.tick();
        button->set_text("Run it again");
        made.tick();
        label->set_text("Ready");
        made.tick();
        button->set_text("Run");
        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_status_text)->Unit(benchmark::kMicrosecond);

// A confirm and a prompt dialog opened over the page and closed, with the frames between.
void Session_dialogs(benchmark::State &state) {
    Session made;

    for ([[maybe_unused]] const auto step : state) {
        made.dialogs->show(std::make_unique<ttk::ConfirmDialog>(
                "Throw it away?", "It cannot be brought back.", "Throw away", true, [] {}));

        for (int at = 0; at < 8; ++at) {
            made.tick();
        }

        made.dialogs->show(
                std::make_unique<ttk::PromptDialog>("Name it", "Name", "untitled", "Keep", [](const std::string &) {}));

        for (int at = 0; at < 8; ++at) {
            made.tick();
        }

        made.root().wrote("x");
        made.tick();
        made.dialogs->dismiss();
        made.dialogs->dismiss();
        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_dialogs)->Unit(benchmark::kMicrosecond);

// Four notices posted, shown sliding in and counting down, then cleared.
void Session_toasts(benchmark::State &state) {
    Session made;
    std::vector<ttk::Notice> notices;

    notices.reserve(4);

    for (int at = 0; at < 4; ++at) {
        notices.push_back(ttk::Notice{
                .id = at,
                .severity = static_cast<ttk::Severity>(at % 4),
                .title = "Notice " + std::to_string(at),
                .body = bench::Fixtures::paragraph(1),
                .duration = 4000,
        });
    }

    for ([[maybe_unused]] const auto step : state) {
        made.toasts->set_messages(notices);

        for (int at = 0; at < 30; ++at) {
            made.tick();
        }

        made.toasts->set_messages({});

        for (int at = 0; at < 30; ++at) {
            made.tick();
        }
    }

    made.report(state);
}

BENCHMARK(Session_toasts)->Unit(benchmark::kMicrosecond);

// The pointer rests over each control in view until its tooltip shows.
void Session_tooltips(benchmark::State &state) {
    Session made;
    const std::vector<BLPoint> stops = made.stops();

    for ([[maybe_unused]] const auto step : state) {
        for (const BLPoint at : stops) {
            made.root().motion(at.x, at.y);

            const ttk::Widget *over = made.root().hovered();

            made.tips->point(over != nullptr ? over->hint : std::string(),
                             over != nullptr ? over->box() : BLRect{},
                             at.x,
                             at.y,
                             made.canvas.now());

            for (int rest = 0; rest < 4; ++rest) {
                made.count(made.canvas.frame_at(made.canvas.tick(8.0)));
            }
        }
    }

    state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(stops.size()));

    made.report(state);
}

BENCHMARK(Session_tooltips)->Unit(benchmark::kMicrosecond);

// The page idle with its spinner, status and busy card turning: what a still window costs a frame.
void Session_idle_animation(benchmark::State &state) {
    Session made;

    for ([[maybe_unused]] const auto step : state) {
        made.tick();
    }

    made.report(state);
}

BENCHMARK(Session_idle_animation);

// A card dragged across the grid and dropped, which reorders it.
void Session_card_drag(benchmark::State &state) {
    Session made;

    made.scroll->scroll_to(made.scroll->reach());
    made.tick();

    const ttk::Widget *card = nullptr;

    for (ttk::Widget *one : made.clickable) {
        if (dynamic_cast<ttk::Card *>(one) != nullptr && one->box().y > 0.0 && one->box().y + one->box().h < TALL) {
            card = one;
            break;
        }
    }

    if (card == nullptr) {
        state.SkipWithMessage("No card in view");

        return;
    }

    for ([[maybe_unused]] const auto step : state) {
        const BLRect at = card->box();
        const double x = at.x + 40.0;
        const double y = at.y + 40.0;

        made.root().motion(x, y);
        made.root().press(ttk::Pointer{.x = x, .y = y});

        for (int move = 1; move <= 24; ++move) {
            made.root().motion(x + (move * 12.0), y + (move * 3.0));
            made.tick();
        }

        made.root().release(ttk::Pointer{.x = x + 288.0, .y = y + 72.0});

        for (int settle = 0; settle < 60 && made.root().busy(); ++settle) {
            made.tick();
        }
    }

    made.report(state);
}

BENCHMARK(Session_card_drag)->Unit(benchmark::kMicrosecond);

// A window edge dragged through sizes, relaid and repainted whole each time as a resize is.
void Session_resize(benchmark::State &state) {
    Session made;
    int frames = 0;

    for ([[maybe_unused]] const auto step : state) {
        for (int at = 0; at < 16; ++at) {
            const int wide = WIDE - (at * 24);
            const int tall = TALL - (at * 12);

            made.canvas.resize(wide, tall);
            made.root().relayout();
            made.tick();
            ++frames;
        }

        made.canvas.resize(WIDE, TALL);
        made.root().relayout();
        made.tick();
        ++frames;
    }

    state.SetItemsProcessed(frames);

    made.report(state);
}

BENCHMARK(Session_resize)->Unit(benchmark::kMillisecond);

// The shade flipped, which restyles every widget and repaints the window.
void Session_shade_flip(benchmark::State &state) {
    Session made;
    int flips = 0;

    for ([[maybe_unused]] const auto step : state) {
        ttk::Theme::set_mode(flips++ % 2 == 0 ? ttk::Theme::Mode::Light : ttk::Theme::Mode::Dark);
        made.root().damage_all();
        made.tick();
    }

    ttk::Theme::set_mode(ttk::Theme::Mode::System);

    made.report(state);
}

BENCHMARK(Session_shade_flip)->Unit(benchmark::kMicrosecond);

void Format_paths(benchmark::State &state) {
    const std::string path =
            "/home/user/.local/share/session/a/path/that/is/elided/from/the/middle/when/room/runs/out.txt";

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(ttk::Format::pretty_path(path));
        benchmark::DoNotOptimize(ttk::Format::fit_path(path, 40));
        benchmark::DoNotOptimize(ttk::Format::directory_of(path));
        benchmark::DoNotOptimize(ttk::Format::file_name(path));
        benchmark::DoNotOptimize(ttk::Format::bytes(123456789ULL));
    }
}

BENCHMARK(Format_paths);
}
