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
#include <utility>

#include <gtest/gtest.h>

#include "Mount.h"
#include "support/Canvas.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/RichText.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace {
using ttk::RichText;

constexpr BLRect BOX{20, 20, 360, 200};

class RichTextTest : public controls::Painted {
protected:
    tests::Canvas canvas;

    ttk::TextView *show(RichText text, const BLRect &spot = BOX) {
        auto made = std::make_unique<ttk::TextView>();

        made->set_rich(std::move(text));

        return controls::mount(canvas, std::move(made), spot);
    }

    ttk::TextView *scrolled(RichText text, ttk::Scroll *&scroll) {
        auto held = std::make_unique<ttk::Scroll>();
        auto *view = static_cast<ttk::TextView *>(held->hold(std::make_unique<ttk::TextView>()));

        view->set_rich(std::move(text));
        scroll = controls::mount(canvas, std::move(held), BOX);

        return view;
    }

    static RichText prose(const std::string &text) {
        RichText made;

        made.text(text);

        return made;
    }

    static std::string copied(ttk::TextView *view) {
        view->select_all();

        return view->selection();
    }

    static RichText far_heading() {
        RichText made;

        made.link("Down", "#far");

        for (int at = 0; at < 40; ++at) {
            made.paragraph();
            made.text("Filler paragraph.");
        }

        made.heading(2);
        made.text("Far away");
        made.anchor("far");

        for (int at = 0; at < 40; ++at) {
            made.paragraph();
            made.text("More filler.");
        }

        return made;
    }
};

TEST_F(RichTextTest, CopiesBlocksItemsAndCells) {
    RichText text;

    text.heading(1);
    text.text("Title");
    text.paragraph();
    text.text("Some ");
    text.text("bold", RichText::Strong);
    text.text(" and ");
    text.text("code", RichText::Code);
    text.item(RichText::Marker::Disc);
    text.text("one");
    text.close();
    text.tighten();
    text.item("2.");
    text.text("two");
    text.close();
    text.table(2);
    text.cell(ttk::Align::Start, true);
    text.text("a");
    text.cell(ttk::Align::End, true);
    text.text("b");
    text.cell();
    text.text("c");
    text.cell();
    text.text("d");

    EXPECT_EQ(copied(show(std::move(text))), "Title\n\nSome bold and code\n\none\ntwo\n\na\tb\nc\td");
}

TEST_F(RichTextTest, CodeKeepsItsSpacingAndTakesTabsAsSpaces) {
    RichText text;

    text.code();
    text.text("a  b\n\tc\n");

    EXPECT_EQ(copied(show(std::move(text))), "a  b\n    c");
}

TEST_F(RichTextTest, AShortLastRowEndsInEmptyCells) {
    RichText text;

    text.table(2);

    for (const char *each : {"a", "b", "c"}) {
        text.cell();
        text.text(each);
    }

    EXPECT_EQ(copied(show(std::move(text))), "a\tb\nc\t");
}

TEST_F(RichTextTest, TextAfterARuleStartsAParagraph) {
    RichText text;

    text.text("above");
    text.rule();
    text.text("below");

    EXPECT_EQ(copied(show(std::move(text))), "above\n\nbelow");
}

TEST_F(RichTextTest, WrapsAtTheWidthAndCopiesTheSentence) {
    const std::string sentence = "the quick brown fox jumps over the lazy dog again and again";
    ttk::TextView *view = show(prose(sentence), BLRect{20, 20, 120, 200});

    EXPECT_GT(view->rows(), 1U);
    EXPECT_EQ(copied(view), sentence);
}

TEST_F(RichTextTest, CutsAWordWiderThanTheView) {
    const std::string word(80, 'x');
    ttk::TextView *view = show(prose(word), BLRect{20, 20, 100, 200});

    EXPECT_GT(view->rows(), 1U);
    EXPECT_EQ(copied(view), word);
}

TEST_F(RichTextTest, NarrowerIsTaller) {
    ttk::TextView view;

    view.set_rich(prose("A paragraph long enough to wrap once the view is narrow."));

    EXPECT_LT(view.natural_height(tests::fonts(), 400.0), view.natural_height(tests::fonts(), 120.0));
}

TEST_F(RichTextTest, PointsAtLinks) {
    RichText text;

    text.link("a link", "https://example.com");
    text.text(" and text");

    const ttk::TextView *view = show(std::move(text));
    const BLRect box = view->box();

    EXPECT_EQ(view->cursor_at(box.x + 4.0, box.y + 6.0), ttk::Cursor::Pointer);
    EXPECT_EQ(view->cursor_at(box.x + box.w - 4.0, box.y + 6.0), ttk::Cursor::Text);
}

TEST_F(RichTextTest, AnchorLinkScrollsTheBlockToTheTop) {
    ttk::Scroll *scroll = nullptr;
    const ttk::TextView *view = scrolled(far_heading(), scroll);

    controls::click(canvas.root(), view->box().x + 4.0, view->box().y + 6.0);
    canvas.frame();

    ASSERT_GT(scroll->offset(), 0.0);

    controls::sweep(canvas.root(), BOX.x + 1.0, BOX.y + 8.0, BOX.x + BOX.w - 1.0, BOX.y + 8.0);

    EXPECT_EQ(view->selection(), "Far away");
}

TEST_F(RichTextTest, DraggingOverALinkDoesNotFollowIt) {
    ttk::Scroll *scroll = nullptr;
    const ttk::TextView *view = scrolled(far_heading(), scroll);

    controls::sweep(canvas.root(), view->box().x + 2.0, view->box().y + 6.0, view->box().x + 20.0, view->box().y + 6.0);

    EXPECT_EQ(scroll->offset(), 0.0);
}

TEST_F(RichTextTest, SetRowsLeavesTheDocument) {
    ttk::TextView *view = show(prose("Title"));

    view->set_rows({"plain"});

    EXPECT_EQ(view->rows(), 1U);
    EXPECT_EQ(copied(view), "plain");
}

TEST_F(RichTextTest, ASelectionRepaintsAsAFullFrameWould) {
    RichText text;

    text.heading(1);
    text.text("Title");
    text.quote();
    text.text("quoted", RichText::Emphasis);
    text.close();
    text.item(RichText::Marker::Ticked);
    text.text("done", RichText::Struck);
    text.close();
    text.code();
    text.text("code");
    text.table(2);
    text.cell();
    text.text("a");
    text.cell();
    text.text("b");

    const ttk::TextView *view = show(std::move(text));

    canvas.frame();
    controls::sweep(canvas.root(), BOX.x + 10.0, BOX.y + 10.0, BOX.x + 60.0, BOX.y + 120.0);
    canvas.frame();

    EXPECT_FALSE(view->selection().empty());
    EXPECT_TRUE(canvas.matches_full());
}
}
