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
#include <string_view>

#include <gtest/gtest.h>

#include "Mount.h"
#include "support/Canvas.h"
#include "ttk/toolkit/Markdown.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace {
constexpr BLRect BOX{20, 20, 360, 200};

class MarkdownTest : public controls::Painted {
protected:
    tests::Canvas canvas;

    std::string copied(const std::string_view source) {
        auto made = std::make_unique<ttk::TextView>();

        made->set_rich(ttk::Markdown::parse(source));

        ttk::TextView *view = controls::mount(canvas, std::move(made), BOX);

        view->select_all();

        return view->selection();
    }
};

TEST_F(MarkdownTest, CopiesTheTextAsDrawn) {
    EXPECT_EQ(copied("# Title\n\nSome *soft*\nbreak and `code`.\n\n- one\n- two\n"),
              "Title\n\nSome soft break and code.\n\none\ntwo");
}

TEST_F(MarkdownTest, CodeKeepsItsLinesAndSpacing) {
    EXPECT_EQ(copied("```\na  b\n\tc\n```\n"), "a  b\n    c");
}

TEST_F(MarkdownTest, TableCellsCopyWithTabs) {
    EXPECT_EQ(copied("| a | b |\n|---|---|\n| c | d |\n"), "a\tb\nc\td");
}

TEST_F(MarkdownTest, EntitiesAreDecoded) {
    EXPECT_EQ(copied("&amp; &copy; &#65; &#x42;"), "& © A B");
}

TEST_F(MarkdownTest, RawHtmlIsLeftOut) {
    EXPECT_EQ(copied("a <span>b</span><br>c\n\n<div>\nblock\n</div>\n"), "a b\nc");
}

TEST_F(MarkdownTest, AlertsFootnotesAndImagesShowAsText) {
    EXPECT_EQ(copied("> [!TIP]\n> Use it.\n\nSee![](pic.png) this[^1].\n\n[^1]: The note.\n"),
              "Tip\n\nUse it.\n\nSeeimage this[1].\n\nThe note.");
}

// The link wraps a badge, which follows the link rather than its picture.
TEST_F(MarkdownTest, HeadingsTakeTheAnchorsGitHubGivesThem) {
    std::string source = "[![Down](down.png)](#far-away-1)\n\n## Far away\n\n";

    for (int at = 0; at < 40; ++at) {
        source += "Filler paragraph.\n\n";
    }

    source += "## Far away\n\n";

    for (int at = 0; at < 40; ++at) {
        source += "More filler.\n\n";
    }

    auto held = std::make_unique<ttk::Scroll>();
    auto *view = static_cast<ttk::TextView *>(held->hold(std::make_unique<ttk::TextView>()));

    view->set_rich(ttk::Markdown::parse(source));

    const ttk::Scroll *scroll = controls::mount(canvas, std::move(held), BOX);

    controls::click(canvas.root(), view->box().x + 4.0, view->box().y + 6.0);
    canvas.frame();

    EXPECT_GT(scroll->offset(), 200.0);
}
}
