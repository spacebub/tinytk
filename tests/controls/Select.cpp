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
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "Mount.h"
#include "support/Canvas.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/controls/Select.h"
#include "ttk/toolkit/controls/TextBox.h"
#include "ttk/toolkit/layout/Box.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace {
using controls::key;
namespace Code = ttk::Code;

constexpr BLRect BOX{20, 10, 240, 80};
constexpr double ROW = 32.0;

std::vector<std::string> options(const int count) {
    std::vector<std::string> out;

    out.reserve(static_cast<std::size_t>(count));

    for (int at = 0; at < count; ++at) {
        out.push_back("Option " + std::to_string(at));
    }

    return out;
}

class SelectTest : public controls::Painted {
protected:
    tests::Canvas canvas;
    std::vector<int> picked;
    std::vector<bool> openWhenPicked;
    ttk::Select *select = nullptr;

    ttk::Select *make(const int count = 3, std::string label = "Port", const BLRect &spot = BOX) {
        auto made = std::make_unique<ttk::Select>(std::move(label), [this](const int index) {
            picked.push_back(index);
            openWhenPicked.push_back(select->open());
        });

        made->set_options(options(count));
        select = controls::mount(canvas, std::move(made), spot);

        return select;
    }

    [[nodiscard]] BLRect frame() const {
        BLRect box = select->children().back()->box();

        box.h = ttk::Theme::control;

        return box;
    }

    void click_frame() {
        const BLRect box = frame();

        controls::click(canvas.root(), box.x + (box.w / 2.0), box.y + (box.h / 2.0));
    }

    [[nodiscard]] ttk::Widget *list() {
        const auto &held = canvas.root().layer(ttk::Root::POPUPS)->children();

        return held.empty() ? nullptr : held.back().get();
    }

    void click_row(const int row) {
        const BLRect box = list()->box();

        controls::click(canvas.root(), box.x + 40.0, box.y + 5.0 + (row * ROW) + (ROW / 2.0));
    }

    std::vector<std::uint32_t> field_pixels() {
        const BLRect box = frame();

        canvas.full();

        return controls::pixels_in(canvas,
                                   BLRectI{static_cast<int>(box.x),
                                           static_cast<int>(box.y),
                                           static_cast<int>(box.w),
                                           static_cast<int>(box.h)});
    }

    // Leaves room above the select, so a scroll down keeps it in the window.
    ttk::Scroll *on_a_long_page() {
        auto page = ttk::Box::column();

        page->pad(20.0)->cross(ttk::Box::Place::Start);
        page->fixedHeight = 2000.0;
        page->append(std::make_unique<ttk::Box>(ttk::Box::Flow::Column))->fixedHeight = 120.0;
        select = page->append(std::make_unique<ttk::Select>("Port", [](int /*index*/) {}));
        select->set_options(options(3));

        auto *scroll = canvas.root().content()->append(std::make_unique<ttk::Scroll>());

        scroll->hold(std::move(page));
        canvas.root().relayout();
        canvas.frame();

        return scroll;
    }

    void settle_animations() {
        for (int step = 0; step < 20; ++step) {
            canvas.frame_at(canvas.root().now() + 0.05);
        }
    }
};

TEST_F(SelectTest, StartsWithNothingCurrentAndClosed) {
    const ttk::Select *made = make();

    EXPECT_EQ(made->current(), -1);
    EXPECT_FALSE(made->open());
}

TEST_F(SelectTest, ClickingTheFieldOpensTheList) {
    make();
    click_frame();

    EXPECT_TRUE(select->open());
    ASSERT_NE(list(), nullptr);
    EXPECT_TRUE(canvas.root().has_dismiss());
}

TEST_F(SelectTest, ClickingTheFieldAgainClosesTheList) {
    make();
    click_frame();
    click_frame();

    EXPECT_FALSE(select->open());
    EXPECT_EQ(list(), nullptr);
    EXPECT_FALSE(canvas.root().has_dismiss());
}

TEST_F(SelectTest, ScrollingThePageUnderTheListClosesIt) {
    on_a_long_page();
    click_frame();

    ASSERT_NE(list(), nullptr);

    const BLRect box = list()->box();

    canvas.root().wheel(-1.0, box.x + box.w + 40.0, box.y + 10.0);
    settle_animations();

    EXPECT_EQ(list(), nullptr) << "the list stayed where the control was";
}

TEST_F(SelectTest, AListOpenedInTheTailOfAWheelGlideStaysOpen) {
    const ttk::Scroll *scroll = on_a_long_page();
    const BLRect field = frame();
    constexpr double STEP = 1.0 / 120.0;

    canvas.root().wheel(-1.0, field.x + 10.0, field.y + 10.0);

    for (int frame = 0; frame * STEP < 0.24; ++frame) {
        canvas.frame_at(canvas.root().now() + STEP);
    }

    const double clicked = scroll->offset();

    click_frame();
    settle_animations();

    ASSERT_GT(scroll->offset(), clicked) << "the glide ended before the click";
    EXPECT_NE(list(), nullptr) << "the last pixels of the glide closed the list";
}

TEST_F(SelectTest, TheListOpensBelowTheFieldWhenItFits) {
    make();
    click_frame();

    const BLRect box = list()->box();

    EXPECT_DOUBLE_EQ(box.x, frame().x);
    EXPECT_DOUBLE_EQ(box.w, frame().w);
    EXPECT_DOUBLE_EQ(box.y, frame().y + frame().h + 4.0);
    EXPECT_DOUBLE_EQ(box.h, (3 * ROW) + 10.0);
}

TEST_F(SelectTest, TheListOpensAboveTheFieldWithoutRoomBelow) {
    make(4, "", BLRect{20, 180, 240, 50});
    click_frame();

    const BLRect box = list()->box();

    EXPECT_DOUBLE_EQ(box.y + box.h, frame().y - 4.0);
}

TEST_F(SelectTest, TheListShowsAtMostNineRows) {
    make(20);
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (9 * ROW) + 10.0);
}

TEST_F(SelectTest, AOneOptionListIsAtLeast44Tall) {
    make(1);
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, 44.0);
}

TEST_F(SelectTest, AClearableListHasARowForThePlaceholder) {
    make(2);
    select->clearable();
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (3 * ROW) + 10.0);
}

TEST_F(SelectTest, NoOptionsNoList) {
    make(0);
    click_frame();

    EXPECT_FALSE(select->open());
    EXPECT_EQ(list(), nullptr);
}

TEST_F(SelectTest, PickingARowClosesTheListThenReports) {
    make();
    click_frame();
    click_row(2);

    EXPECT_EQ(picked, (std::vector<int>{2}));
    EXPECT_EQ(openWhenPicked, (std::vector<bool>{false})) << "the list was still open when selected ran";
    EXPECT_FALSE(select->open());
    EXPECT_EQ(list(), nullptr);
}

TEST_F(SelectTest, PickingDoesNotChangeTheCurrentOption) {
    make();
    select->set_current(0);
    click_frame();
    click_row(1);

    EXPECT_EQ(select->current(), 0);
}

TEST_F(SelectTest, PickingTheCurrentOptionStillReports) {
    make();
    select->set_current(1);
    click_frame();
    click_row(1);

    EXPECT_EQ(picked, (std::vector<int>{1}));
}

TEST_F(SelectTest, PickingThePlaceholderRowReportsMinusOne) {
    make();
    EXPECT_EQ(select->clearable(), select);

    click_frame();
    click_row(0);

    EXPECT_EQ(picked, (std::vector<int>{-1}));
}

TEST_F(SelectTest, AClearableRowShiftsTheOptions) {
    make();
    select->clearable();
    click_frame();
    click_row(1);

    EXPECT_EQ(picked, (std::vector<int>{0}));
}

TEST_F(SelectTest, ClearableTakesEffectAtTheNextOpen) {
    make();
    click_frame();
    select->clearable();
    click_row(0);

    EXPECT_EQ(picked, (std::vector<int>{0})) << "an open list grew a placeholder row";
}

TEST_F(SelectTest, TheListOpensScrolledToTheCurrentOption) {
    make(20);
    select->set_current(15);
    click_frame();

    const BLRect box = list()->box();

    controls::click(canvas.root(), box.x + 40.0, box.y + box.h - 5.0 - (ROW / 2.0));

    EXPECT_EQ(picked, (std::vector<int>{15}));
}

TEST_F(SelectTest, AClickOutsideClosesTheList) {
    make();
    click_frame();
    controls::click(canvas.root(), 390.0, 230.0);

    EXPECT_FALSE(select->open());
    EXPECT_EQ(list(), nullptr);
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, TheRootsDismissClosesTheList) {
    make();
    click_frame();
    canvas.root().dismiss();

    EXPECT_FALSE(select->open());
    EXPECT_EQ(list(), nullptr);
}

TEST_F(SelectTest, ResizingTheWindowClosesTheList) {
    make();
    click_frame();
    canvas.root().resize(500, 300);

    EXPECT_FALSE(select->open());
}

TEST_F(SelectTest, CloseReleasesTheDismissHandler) {
    make();
    click_frame();
    select->close();

    EXPECT_FALSE(select->open());
    EXPECT_FALSE(canvas.root().has_dismiss());
    EXPECT_EQ(list(), nullptr);
}

TEST_F(SelectTest, CloseWhenClosedDoesNothing) {
    make();
    canvas.root().set_dismiss([] {});
    select->close();

    EXPECT_TRUE(canvas.root().has_dismiss()) << "closing a closed select released another popup";
}

TEST_F(SelectTest, ReturnAndSpaceOpenAndClose) {
    make();
    canvas.root().focus(select);

    EXPECT_TRUE(select->key(key(Code::Return)));
    EXPECT_TRUE(select->open());
    EXPECT_TRUE(select->key(key(Code::Space)));
    EXPECT_FALSE(select->open());
    EXPECT_TRUE(canvas.root().key(key(Code::Space)));
    EXPECT_TRUE(select->open());
}

TEST_F(SelectTest, DownReportsTheNextOption) {
    make();
    select->set_current(0);

    EXPECT_TRUE(select->key(key(Code::Down)));
    EXPECT_EQ(picked, (std::vector<int>{1}));
    EXPECT_EQ(select->current(), 0);
}

TEST_F(SelectTest, DownFromNothingReportsTheFirst) {
    make();

    EXPECT_TRUE(select->key(key(Code::Down)));
    EXPECT_EQ(picked, (std::vector<int>{0}));
}

TEST_F(SelectTest, DownAtTheLastOptionIsNotConsumed) {
    make();
    select->set_current(2);

    EXPECT_FALSE(select->key(key(Code::Down)));
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, UpReportsThePreviousOption) {
    make();
    select->set_current(2);

    EXPECT_TRUE(select->key(key(Code::Up)));
    EXPECT_EQ(picked, (std::vector<int>{1}));
}

TEST_F(SelectTest, UpAtTheFirstOptionIsNotConsumed) {
    make();
    select->set_current(0);

    EXPECT_FALSE(select->key(key(Code::Up)));
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, UpAtTheFirstOptionOfAClearableSelectReportsMinusOne) {
    make();
    select->clearable();
    select->set_current(0);

    EXPECT_TRUE(select->key(key(Code::Up)));
    EXPECT_EQ(picked, (std::vector<int>{-1}));

    select->set_current(-1);

    EXPECT_FALSE(select->key(key(Code::Up)));
    EXPECT_EQ(picked.size(), 1U);
}

TEST_F(SelectTest, OtherKeysAreNotConsumed) {
    make();

    EXPECT_FALSE(select->key(key(Code::Left)));
    EXPECT_FALSE(select->key(key(Code::Right)));
    EXPECT_FALSE(select->key(key(Code::Tab)));
    EXPECT_FALSE(select->key(key('a')));
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, SetCurrentDoesNotReport) {
    make();
    select->set_current(1);

    EXPECT_EQ(select->current(), 1);
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, AnOutOfRangeCurrentShowsThePlaceholder) {
    make();

    const std::vector<std::uint32_t> none = field_pixels();

    select->set_current(7);

    EXPECT_EQ(select->current(), 7);
    EXPECT_EQ(field_pixels(), none);

    select->set_current(1);

    EXPECT_NE(field_pixels(), none) << "a current option looked like the placeholder";
}

TEST_F(SelectTest, SetOptionsKeepsTheCurrentIndex) {
    make();
    select->set_current(2);
    select->set_options(options(5));

    EXPECT_EQ(select->current(), 2);

    select->set_options(std::vector<std::string>{"only"});

    EXPECT_EQ(select->current(), 2);
}

TEST_F(SelectTest, SetOptionsWithTheSameOptionsRepaintsNothing) {
    make();
    canvas.frame();

    const std::vector<std::string> same = options(3);

    select->set_options(same);

    EXPECT_FALSE(canvas.root().dirty());

    select->set_options(options(3));

    EXPECT_FALSE(canvas.root().dirty());
}

TEST_F(SelectTest, AnOpenListKeepsTheOptionsItOpenedWith) {
    make(3);
    click_frame();

    const double tall = list()->box().h;

    select->set_options(options(8));

    EXPECT_DOUBLE_EQ(list()->box().h, tall);

    click_row(2);

    EXPECT_EQ(picked, (std::vector<int>{2}));
}

TEST_F(SelectTest, PlaceholderReplacesTheDefaultText) {
    make();

    const std::vector<std::uint32_t> standard = field_pixels();

    EXPECT_EQ(select->placeholder("Pick one"), select);
    EXPECT_NE(field_pixels(), standard);
}

TEST_F(SelectTest, TheBadgeOfTheCurrentOptionIsDrawnInTheField) {
    make();
    select->set_current(0);

    const std::vector<std::uint32_t> plain = field_pixels();

    select->set_badges(std::vector<std::string>{"", "fast"});

    EXPECT_EQ(field_pixels(), plain) << "another option's badge reached the field";

    select->set_badges(std::vector<std::string>{"new"});

    EXPECT_NE(field_pixels(), plain);
}

TEST_F(SelectTest, SetBadgesWithTheSameBadgesRepaintsNothing) {
    make();

    const std::vector<std::string> badges{"a", "b"};

    select->set_badges(badges);
    canvas.frame();
    select->set_badges(badges);

    EXPECT_FALSE(canvas.root().dirty());

    select->set_badges(std::vector<std::string>{"a", "b"});

    EXPECT_FALSE(canvas.root().dirty());
}

TEST_F(SelectTest, NaturalWidthIsAtLeast200) {
    ttk::Select made("", nullptr);

    EXPECT_GE(made.natural_width(tests::fonts()), 200.0);

    made.fixedWidth = 120.0;

    EXPECT_DOUBLE_EQ(made.natural_width(tests::fonts()), 120.0);
}

TEST_F(SelectTest, OnlyTheFieldTakesThePointer) {
    make();

    const BLRect box = frame();
    const BLRect caption = select->children().front()->box();

    EXPECT_EQ(select->at(box.x + 5.0, box.y + 5.0), select);
    EXPECT_EQ(select->at(caption.x + 2.0, caption.y + 2.0), nullptr);
    EXPECT_EQ(select->at(box.x + 5.0, box.y + box.h + 2.0), nullptr);
}

TEST_F(SelectTest, ADisabledSelectIgnoresThePointer) {
    make();
    select->set_enabled(false);

    const BLRect box = frame();

    EXPECT_EQ(select->at(box.x + 5.0, box.y + 5.0), nullptr);
    EXPECT_FALSE(select->press(ttk::Pointer{.x = box.x + 5.0, .y = box.y + 5.0}));

    click_frame();

    EXPECT_FALSE(select->open());
}

TEST_F(SelectTest, AHiddenSelectIgnoresThePointer) {
    make();
    select->set_visible(false);

    const BLRect box = frame();

    EXPECT_EQ(select->at(box.x + 5.0, box.y + 5.0), nullptr);
}

TEST_F(SelectTest, ReleasingOffTheSelectDoesNotOpen) {
    make();

    const BLRect box = frame();

    canvas.root().press(ttk::Pointer{.x = box.x + 5.0, .y = box.y + 5.0});
    canvas.root().release(ttk::Pointer{.x = 390.0, .y = 230.0});

    EXPECT_FALSE(select->open());
}

TEST_F(SelectTest, TooltipSetsTheHint) {
    make();

    EXPECT_EQ(select->tooltip("Which port"), select);
    EXPECT_EQ(select->hint, "Which port");
}

TEST_F(SelectTest, AnEmptyCaptionIsHidden) {
    make(3, "");

    EXPECT_DOUBLE_EQ(frame().y, BOX.y);
}

TEST_F(SelectTest, HoverStartsAnAnimationThatEnds) {
    make();
    canvas.root().advance(0.0);

    const BLRect box = frame();

    canvas.root().motion(box.x + 5.0, box.y + 5.0);

    EXPECT_TRUE(canvas.root().busy());

    settle_animations();

    EXPECT_FALSE(canvas.root().busy());
}

TEST_F(SelectTest, OpenFieldIsOutlinedInTheAccent) {
    make();

    const BLRect box = frame();
    const int x = static_cast<int>(box.x + (box.w / 2.0));
    const int y = static_cast<int>(std::round(box.y));
    const ttk::Theme::Palette &palette = ttk::Theme::palette();

    canvas.full();

    EXPECT_FALSE(controls::leans(canvas.at(x, y), palette.accent, palette.border));

    click_frame();
    canvas.root().motion(390.0, 230.0);
    settle_animations();

    EXPECT_TRUE(controls::leans(canvas.at(x, y), palette.accent, palette.border));
}

TEST_F(SelectTest, TheChevronTurnsWhileOpen) {
    make();

    const BLRect box = frame();
    const BLRectI chevron{
            static_cast<int>(box.x + box.w - 32.0), static_cast<int>(box.y + 8.0), 28, static_cast<int>(box.h - 16.0)};

    canvas.root().motion(390.0, 230.0);
    settle_animations();
    canvas.full();

    const std::vector<std::uint32_t> closed = controls::pixels_in(canvas, chevron);

    click_frame();
    canvas.root().motion(390.0, 230.0);
    settle_animations();
    canvas.full();

    EXPECT_NE(controls::pixels_in(canvas, chevron), closed);
}

TEST_F(SelectTest, PartialRepaintsMatchAFullOne) {
    make(12);
    select->set_current(4);
    select->set_badges(std::vector<std::string>{"a", "b", "c", "d", "e"});
    click_frame();
    settle_animations();
    click_row(2);
    settle_animations();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(SelectTest, ThePickedPlaceholderRowIsDrawnAsAPickedOption) {
    const std::vector<std::string> named{"(Default)", "Other"};

    make();
    select->set_options(named);
    select->clearable();
    click_frame();
    canvas.full();

    const BLRect box = list()->box();
    const auto row = [&box](const int at) {
        return BLRectI{static_cast<int>(box.x + 5.0),
                       static_cast<int>(box.y + 5.0 + (at * ROW)),
                       static_cast<int>(box.w - 10.0),
                       static_cast<int>(ROW)};
    };
    const std::vector<std::uint32_t> placeholder = controls::pixels_in(canvas, row(0));

    click_frame();
    select->set_current(0);
    click_frame();
    canvas.full();

    EXPECT_EQ(controls::pixels_in(canvas, row(1)), placeholder);
}

TEST_F(SelectTest, APickedDisabledRowIsDrawnAsAnyDisabledRow) {
    make();
    select->set_options(std::vector<std::string>{"Same", "Same"});
    select->set_disabled({true, true});
    select->set_current(0);
    click_frame();
    canvas.root().motion(390.0, 230.0);
    settle_animations();
    canvas.full();

    const BLRect box = list()->box();
    const auto row = [&box](const int at) {
        return BLRectI{static_cast<int>(box.x + 5.0),
                       static_cast<int>(box.y + 5.0 + (at * ROW)),
                       static_cast<int>(box.w - 10.0),
                       static_cast<int>(ROW)};
    };

    EXPECT_EQ(controls::pixels_in(canvas, row(0)), controls::pixels_in(canvas, row(1)));
}

TEST_F(SelectTest, AnOutOfRangeCurrentStepsFromTheNearerEnd) {
    make();
    select->set_current(7);

    EXPECT_TRUE(select->key(key(Code::Up)));
    EXPECT_FALSE(select->key(key(Code::Down)));

    select->set_current(-5);

    EXPECT_TRUE(select->key(key(Code::Down)));
    EXPECT_FALSE(select->key(key(Code::Up)));
    EXPECT_EQ(picked, (std::vector<int>{2, 0}));
}

TEST_F(SelectTest, ADisabledRowShowsNoHandCursor) {
    make();
    select->set_disabled({false, true});
    click_frame();

    const BLRect box = list()->box();
    const double x = box.x + 40.0;

    EXPECT_EQ(list()->cursor_at(x, box.y + 5.0 + (ROW / 2.0)), ttk::Cursor::Pointer);
    EXPECT_EQ(list()->cursor_at(x, box.y + 5.0 + ROW + (ROW / 2.0)), ttk::Cursor::Default);
}

TEST_F(SelectTest, ADisabledRowIgnoresAClick) {
    make();
    select->set_disabled({false, true});
    click_frame();
    click_row(1);

    EXPECT_TRUE(picked.empty());
    EXPECT_TRUE(select->open()) << "a click on a disabled row closed the list";

    click_row(2);

    EXPECT_EQ(picked, (std::vector<int>{2}));
}

TEST_F(SelectTest, AClearableRowShiftsTheDisabledFlags) {
    make();
    select->clearable();
    select->set_disabled({true});
    click_frame();
    click_row(1);

    EXPECT_TRUE(picked.empty());

    click_row(0);

    EXPECT_EQ(picked, (std::vector<int>{-1})) << "the placeholder row took the first option's flag";
}

TEST_F(SelectTest, DownStepsOverDisabledOptions) {
    make(4);
    select->set_current(0);
    select->set_disabled({false, true, true});

    EXPECT_TRUE(select->key(key(Code::Down)));
    EXPECT_EQ(picked, (std::vector<int>{3}));
}

TEST_F(SelectTest, UpStepsOverDisabledOptions) {
    make(4);
    select->set_current(3);
    select->set_disabled({false, true, true});

    EXPECT_TRUE(select->key(key(Code::Up)));
    EXPECT_EQ(picked, (std::vector<int>{0}));
}

TEST_F(SelectTest, OnlyDisabledOptionsLeftIsNotConsumed) {
    make();
    select->set_current(0);
    select->set_disabled({false, true, true});

    EXPECT_FALSE(select->key(key(Code::Down)));

    select->set_current(2);
    select->set_disabled({true, true, false});

    EXPECT_FALSE(select->key(key(Code::Up)));
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, UpOverDisabledOptionsReachesThePlaceholder) {
    make();
    select->clearable();
    select->set_current(1);
    select->set_disabled({true});

    EXPECT_TRUE(select->key(key(Code::Up)));
    EXPECT_EQ(picked, (std::vector<int>{-1}));
}

TEST_F(SelectTest, ADisabledCurrentOptionIsDrawnFaint) {
    make();
    select->set_current(0);

    const std::vector<std::uint32_t> plain = field_pixels();

    select->set_disabled({false, true});

    EXPECT_EQ(field_pixels(), plain) << "another option's flag reached the field";

    select->set_disabled({true});

    EXPECT_NE(field_pixels(), plain);
}

TEST_F(SelectTest, SetDisabledWithTheSameFlagsRepaintsNothing) {
    make();
    select->set_disabled({false, true});
    canvas.frame();
    select->set_disabled({false, true});

    EXPECT_FALSE(canvas.root().dirty());
}

TEST_F(SelectTest, ADisabledRowTakesNoHoverTint) {
    make();
    select->set_disabled({false, true});
    click_frame();
    canvas.root().motion(390.0, 230.0);
    settle_animations();
    canvas.full();

    const BLRect box = list()->box();
    const BLRectI row{static_cast<int>(box.x + 5.0),
                      static_cast<int>(box.y + 5.0 + ROW),
                      static_cast<int>(box.w - 10.0),
                      static_cast<int>(ROW)};
    const std::vector<std::uint32_t> still = controls::pixels_in(canvas, row);

    canvas.root().motion(box.x + 40.0, box.y + 5.0 + ROW + (ROW / 2.0));
    canvas.full();

    EXPECT_EQ(controls::pixels_in(canvas, row), still);

    const BLRectI below{row.x, row.y + static_cast<int>(ROW), row.w, row.h};
    const std::vector<std::uint32_t> idle = controls::pixels_in(canvas, below);

    canvas.root().motion(box.x + 40.0, box.y + 5.0 + (2 * ROW) + (ROW / 2.0));
    canvas.full();

    EXPECT_NE(controls::pixels_in(canvas, below), idle) << "an enabled row took no tint either";
}

TEST_F(SelectTest, HeadingsAreRowsInFrontOfTheirOptions) {
    make(2);
    select->set_headings({{.before = 0, .text = "First"}, {.before = 1, .text = "Second"}});
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (4 * ROW) + 10.0);

    click_row(3);

    EXPECT_EQ(picked, (std::vector<int>{1}));
}

TEST_F(SelectTest, AHeadingCannotBePicked) {
    make(3);
    select->set_headings({{.before = 1, .text = "Second"}});
    click_frame();

    const BLRect box = list()->box();

    EXPECT_EQ(list()->cursor_at(box.x + 40.0, box.y + 5.0 + ROW + (ROW / 2.0)), ttk::Cursor::Default);

    click_row(1);

    EXPECT_TRUE(picked.empty());
    EXPECT_TRUE(select->open()) << "a click on a heading closed the list";

    click_row(2);

    EXPECT_EQ(picked, (std::vector<int>{1}));
}

TEST_F(SelectTest, HeadingsFollowThePlaceholderRow) {
    make(2);
    select->clearable();
    select->set_headings({{.before = 0, .text = "All"}});
    click_frame();
    click_row(0);
    click_frame();
    click_row(2);

    EXPECT_EQ(picked, (std::vector<int>{-1, 0}));
}

TEST_F(SelectTest, AHeadingTakesNoHoverTint) {
    make(3);
    select->set_headings({{.before = 1, .text = "Second"}});
    click_frame();
    canvas.root().motion(390.0, 230.0);
    settle_animations();
    canvas.full();

    const BLRect box = list()->box();
    const BLRectI row{static_cast<int>(box.x + 5.0),
                      static_cast<int>(box.y + 5.0 + ROW),
                      static_cast<int>(box.w - 10.0),
                      static_cast<int>(ROW)};
    const std::vector<std::uint32_t> still = controls::pixels_in(canvas, row);

    canvas.root().motion(box.x + 40.0, box.y + 5.0 + ROW + (ROW / 2.0));
    canvas.full();

    EXPECT_EQ(controls::pixels_in(canvas, row), still);
}

TEST_F(SelectTest, KeysStepOverHeadings) {
    make(3);
    select->set_headings({{.before = 1, .text = "Second"}});
    select->set_current(0);

    EXPECT_TRUE(select->key(key(Code::Down)));
    EXPECT_EQ(picked, (std::vector<int>{1}));
}

TEST_F(SelectTest, HeadingsCountTowardTheNineRows) {
    make(8);
    select->set_headings({{.before = 0, .text = "First"}, {.before = 4, .text = "Second"}});
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (9 * ROW) + 10.0);
}

TEST_F(SelectTest, AHeadingPastTheLastOptionIsNotShown) {
    make(2);
    select->set_headings({{.before = 2, .text = "None"}});
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (2 * ROW) + 10.0);
}

TEST_F(SelectTest, TheListOpensScrolledToTheCurrentOptionPastHeadings) {
    make(20);
    select->set_headings({{.before = 0, .text = "First"}, {.before = 5, .text = "Second"}});
    select->set_current(15);
    click_frame();

    const BLRect box = list()->box();

    controls::click(canvas.root(), box.x + 40.0, box.y + box.h - 5.0 - (ROW / 2.0));

    EXPECT_EQ(picked, (std::vector<int>{15}));
}

TEST_F(SelectTest, TheFieldShowsNoHeading) {
    make();
    select->set_current(0);

    const std::vector<std::uint32_t> plain = field_pixels();

    select->set_headings({{.before = 0, .text = "First"}});

    EXPECT_EQ(field_pixels(), plain);
}

TEST_F(SelectTest, ALongHeadingIsElidedBeforeThePadding) {
    make(3, "Port", BLRect{20, 10, 200, 80});
    select->set_headings({{.before = 0, .text = "Final Doom Plutonia Exp"}});
    click_frame();
    canvas.full();

    // The last 10 pixels of the row are its right padding.
    const BLRect box = list()->box();
    const std::vector<std::uint32_t> padding = controls::pixels_in(
            canvas,
            BLRectI{static_cast<int>(box.x + box.w - 15.0), static_cast<int>(box.y + 5.0), 10, static_cast<int>(ROW)});

    ASSERT_GE(box.y, 0.0);
    EXPECT_EQ(std::ranges::count(padding, padding.front()), std::ssize(padding)) << "the heading ran past the row";
}

class EditableSelectTest : public SelectTest {
protected:
    std::vector<std::string> typed;

    void make_editable() {
        make();
        select->editable([this](const std::string &text) { typed.push_back(text); });
        canvas.root().relayout();
        canvas.frame();
    }

    [[nodiscard]] ttk::Widget *input() {
        const BLRect box = frame();

        return select->at(box.x + 20.0, box.y + (box.h / 2.0));
    }

    [[nodiscard]] std::string text() { return static_cast<ttk::TextBox *>(input())->text(); }

    void click_text() {
        const BLRect box = frame();

        controls::click(canvas.root(), box.x + 20.0, box.y + (box.h / 2.0));
    }

    void click_chevron() {
        const BLRect box = frame();

        controls::click(canvas.root(), box.x + box.w - 16.0, box.y + (box.h / 2.0));
    }
};

TEST_F(EditableSelectTest, TheTextTakesTypingAndOnlyTheChevronOpensTheList) {
    make_editable();
    click_text();

    EXPECT_FALSE(select->open());
    EXPECT_EQ(canvas.root().focused(), input());

    click_chevron();

    EXPECT_TRUE(select->open());
}

TEST_F(EditableSelectTest, EveryEditIsReportedAndReturnShowsWhatTheOwnerAccepted) {
    make_editable();
    click_text();
    canvas.root().wrote("7");

    EXPECT_EQ(typed, std::vector<std::string>{"7"});

    select->set_text("MAP07");

    EXPECT_EQ(text(), "7") << "the input is left alone while the user types";
    EXPECT_TRUE(canvas.root().key(key(Code::Return)));
    EXPECT_EQ(canvas.root().focused(), select);
    EXPECT_EQ(text(), "MAP07");
}

TEST_F(EditableSelectTest, AClickIntoTheInputSelectsTheShownText) {
    make_editable();
    select->set_current(1);
    click_text();
    canvas.root().wrote("x");

    EXPECT_EQ(typed, std::vector<std::string>{"x"});
}

TEST_F(EditableSelectTest, APickMadeFromTheInputShowsAtOnce) {
    make_editable();
    click_text();
    canvas.root().wrote("x");
    click_chevron();
    click_row(1);

    ASSERT_EQ(picked, std::vector<int>{1});

    select->set_current(1);

    EXPECT_EQ(text(), "Option 1");
}

TEST_F(EditableSelectTest, TheTextShowsWhileNoOptionIsCurrent) {
    make_editable();
    select->set_text("Custom");

    EXPECT_EQ(text(), "Custom");

    select->set_current(2);

    EXPECT_EQ(text(), "Option 2");
}

class ManualSelectTest : public EditableSelectTest {
protected:
    void make_manual(const int count = 3) {
        make(count);
        select->editable([this](const std::string &text) { typed.push_back(text); })->manual("Type a value", "TYPED");
        canvas.root().relayout();
        canvas.frame();
    }

    [[nodiscard]] ttk::TextBox *typer() const {
        return static_cast<ttk::TextBox *>(select->children().back()->children().front().get());
    }

    void click_foot() {
        const BLRect box = list()->box();

        controls::click(canvas.root(), box.x + 40.0, box.y + box.h - 5.0 - (ROW / 2.0));
    }

    [[nodiscard]] std::uint32_t edge() {
        const BLRect box = frame();

        canvas.root().motion(390.0, 230.0);
        settle_animations();
        canvas.full();

        return canvas.at(static_cast<int>(box.x + (box.w / 2.0)), static_cast<int>(std::round(box.y)));
    }
};

TEST_F(ManualSelectTest, AManualSelectWithNoOptionsStillOpensOnTheFootRow) {
    make_manual(0);
    click_frame();

    ASSERT_TRUE(select->open());

    click_foot();

    EXPECT_EQ(canvas.root().focused(), typer());
}

TEST_F(ManualSelectTest, AClickOnTheTextOpensTheListWhileManualIsOff) {
    make_manual();
    click_text();

    EXPECT_TRUE(select->open());
    EXPECT_FALSE(typer()->visible());
}

TEST_F(ManualSelectTest, TheFootRowShowsOnALongListAndTypesOverTheShownOption) {
    make_manual(20);
    select->set_current(1);
    click_frame();

    EXPECT_DOUBLE_EQ(list()->box().h, (10 * ROW) + 10.0);

    click_foot();

    EXPECT_FALSE(select->open());
    EXPECT_TRUE(picked.empty());
    EXPECT_EQ(canvas.root().focused(), typer());

    canvas.root().wrote("x");

    EXPECT_EQ(typed, std::vector<std::string>{"x"});
}

TEST_F(ManualSelectTest, LeavingWithManualOffHidesTheInput) {
    make_manual();
    click_frame();
    click_foot();
    canvas.root().wrote("x");

    EXPECT_TRUE(canvas.root().key(key(Code::Return)));
    EXPECT_FALSE(typer()->visible());
    EXPECT_EQ(typer()->text(), "");
}

TEST_F(ManualSelectTest, ManualKeepsTheInputAndOutlinesTheFieldInTheWarning) {
    make_manual();

    const std::uint32_t plain = edge();
    const ttk::Theme::Palette &palette = ttk::Theme::palette();

    click_frame();
    click_foot();
    canvas.root().wrote("x");
    select->set_manual(true);
    select->set_text("x");
    canvas.root().key(key(Code::Return));

    EXPECT_TRUE(typer()->visible());
    EXPECT_EQ(typer()->text(), "x");

    const std::uint32_t outlined = edge();

    EXPECT_NE(outlined, plain);
    EXPECT_TRUE(controls::leans(outlined, palette.warning, palette.border));
}

TEST_F(ManualSelectTest, ARequiredFieldIsOutlinedInTheWarningOnlyWhileEmpty) {
    make();

    const std::uint32_t plain = edge();

    select->set_required(true);

    EXPECT_TRUE(controls::leans(edge(), ttk::Theme::palette().warning, ttk::Theme::palette().border));

    select->set_current(0);

    EXPECT_EQ(edge(), plain);
}

TEST_F(ManualSelectTest, DownDoesNotReachTheFootRow) {
    make_manual();
    select->set_current(2);
    canvas.root().focus(select);

    EXPECT_FALSE(canvas.root().key(key(Code::Down)));
    EXPECT_TRUE(picked.empty());
}

TEST_F(SelectTest, ACompactSelectIsSmallAndFitsWhatItShows) {
    make(3, "")->compact(400.0)->placeholder("Map");

    ttk::Typeface &type = tests::fonts();
    const double empty = select->wanted_width(type);

    select->set_current(0);

    EXPECT_GT(select->wanted_width(type), empty);
    EXPECT_LT(select->wanted_width(type), 200.0);
    EXPECT_DOUBLE_EQ(select->wanted_height(type, 200.0), ttk::Theme::controlSmall);
}

TEST_F(SelectTest, ACompactSelectStopsGrowingAtItsMost) {
    make(0, "")->compact(150.0);
    select->set_options({"An option far too long to fit in a hundred and fifty pixels"});
    select->set_current(0);

    EXPECT_DOUBLE_EQ(select->wanted_width(tests::fonts()), 150.0);
}

TEST_F(SelectTest, TheListOfACompactSelectFitsItsWidestRow) {
    make(0, "", BLRect{300, 10, 80, 40})->compact(400.0);
    select->set_options({"A", "A much longer option than the field"});
    canvas.frame();
    click_frame();

    ASSERT_NE(list(), nullptr);
    EXPECT_GT(list()->box().w, 200.0);
    EXPECT_LE(list()->box().w, 400.0);
    EXPECT_LE(list()->box().x + list()->box().w, 400.0) << "kept inside the window";
}

TEST_F(SelectTest, ACompactSelectRefitsWhenItsValueChangesButNotWhileOpen) {
    on_a_long_page();
    select->compact(400.0);
    select->set_options({"A", "A much longer option"});
    select->set_current(0);
    canvas.frame();

    const double was = select->box().w;

    // What an owner does when an arrow key steps the open list.
    click_frame();
    select->set_current(1);
    canvas.frame();

    EXPECT_NE(list(), nullptr) << "a new value keeps the list open";
    EXPECT_DOUBLE_EQ(select->box().w, was);

    click_frame();
    canvas.frame();

    ASSERT_EQ(list(), nullptr);
    EXPECT_GT(select->box().w, was) << "the field refits once the list closes";
}

TEST_F(SelectTest, HoverOverTheListRepaintsOnlyTheRowsItCrosses) {
    make();
    click_frame();

    ASSERT_NE(list(), nullptr);

    const BLRect box = list()->box();

    canvas.root().motion(box.x + 40.0, box.y + 5.0 + (ROW / 2.0));

    // The chevron of the field turns for the first frames.
    canvas.frame_at(1.0);
    canvas.frame_at(2.0);

    for (const int row : {1, 0}) {
        canvas.root().motion(box.x + 40.0, box.y + 5.0 + (row * ROW) + (ROW / 2.0));

        const std::size_t painted = canvas.frame_at(2.0);

        EXPECT_GT(painted, 0U);
        EXPECT_LE(painted, static_cast<std::size_t>((box.w + 2.0) * ((2.0 * ROW) + 2.0))) << "row " << row;
        EXPECT_TRUE(canvas.nearly_matches_full()) << "row " << row;
    }
}
}
