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
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "Mount.h"
#include "support/Canvas.h"
#include "ttk/draw/Theme.h"
#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/controls/TextEdit.h"

namespace {
using controls::Calls;
using controls::key;
namespace Code = ttk::Code;

constexpr BLRect BOX{20, 20, 360, 200};
constexpr double PAD_X = 10.0;
constexpr double PAD_Y = 8.0;

std::string probe(ttk::TextEdit *edit) {
    edit->wrote("|");

    return edit->text();
}

std::string numbered_lines(const int count) {
    std::string out;

    for (int line = 0; line < count; ++line) {
        out += "L" + std::string(line < 10 ? "0" : "") + std::to_string(line);

        if (line + 1 < count) {
            out += '\n';
        }
    }

    return out;
}

// Lines of numbers with a few far wider than the view, so moving along them scrolls sideways.
std::string ragged_lines(const int count) {
    std::string out;

    for (int line = 0; line < count; ++line) {
        out += "line " + std::to_string(line) + (line % 7 == 3 ? " " + std::string(140, 'w') : std::string());

        if (line + 1 < count) {
            out += '\n';
        }
    }

    return out;
}

// Typing, joining and splitting lines, selecting, undoing and scrolling, a frame after each. Every frame repaints
// only what it damaged, and the window must still read the same as a fresh repaint of it.
void edit_and_compare(tests::Canvas &canvas, ttk::TextEdit *edit, const std::string &mode) {
    canvas.root().focus(edit);
    canvas.frame();

    const std::vector<ttk::Key> keys = {
            controls::key(Code::Down),
            controls::key(Code::Down),
            controls::key(Code::End),
            controls::key(Code::Return),
            controls::key(Code::Backspace),
            controls::key(Code::Backspace),
            controls::key(Code::Left, false, true),
            controls::key(Code::Left, false, true),
            controls::key(Code::Up, false, true),
            controls::key(Code::Delete),
            controls::key('z', true),
            controls::key('z', true, true),
            controls::key(Code::Home),
            controls::key(Code::Down, false, true),
            controls::key(Code::Return),
            controls::key(Code::PageDown),
            controls::key(Code::End),
            controls::key(Code::Backspace),
            controls::key(Code::Home),
            controls::key(Code::Up),
            controls::key(Code::Delete),
            controls::key('z', true),
    };

    int step = 0;

    for (const ttk::Key &pressed : keys) {
        edit->key(pressed);
        canvas.frame();

        EXPECT_TRUE(canvas.nearly_matches_full()) << mode << ": key " << step;

        if (step % 3 == 0) {
            edit->wrote(step % 2 == 0 ? "ab" : "x\ny");
            canvas.frame();

            EXPECT_TRUE(canvas.nearly_matches_full()) << mode << ": typed after key " << step;
        }

        ++step;
    }

    edit->wheel(-1.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    canvas.frame();
    edit->wrote("after the wheel");
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << mode << ": typed after the wheel";
}

class TextEditTest : public controls::Painted {
protected:
    tests::Canvas canvas;
    Calls calls;
    double cw = 0.0;
    double lh = 0.0;

    void SetUp() override {
        Painted::SetUp();

        if (IsSkipped()) {
            return;
        }

        ttk::Typeface &type = tests::fonts();
        const BLFont &font = type.at(ttk::Typeface::mono, ttk::Theme::fontSmall);

        cw = type.width(font, "0000000000") / 10.0;
        lh = std::ceil(type.line_height(font) + 4.0);
    }

    ttk::TextEdit *make(const std::string &text = {},
                        const BLRect &spot = BOX,
                        const ttk::TextEdit::Cog cog = ttk::TextEdit::Cog::Hidden) {
        auto made = std::make_unique<ttk::TextEdit>(calls.recorder(), cog);

        made->set_text(text);

        return controls::mount(canvas, std::move(made), spot);
    }

    ttk::TextEdit *focused(const std::string &text = {}, const BLRect &spot = BOX) {
        ttk::TextEdit *edit = make(text, spot);

        canvas.root().focus(edit);
        canvas.frame();

        return edit;
    }

    [[nodiscard]] double gutter(const std::size_t lines) const {
        return (static_cast<double>(std::max<std::size_t>(2, std::to_string(lines).size())) * cw) + (2.0 * PAD_X);
    }

    [[nodiscard]] static double view_height(const BLRect &spot = BOX) { return spot.h - (2.0 * PAD_Y); }

    [[nodiscard]] static double text_width(const BLRect &spot = BOX, const double gutterWidth = 0.0) {
        return spot.w - ttk::Theme::lane - gutterWidth - PAD_X;
    }

    // The box whose text area is `columns` wide, so wrapped rows hold that many.
    [[nodiscard]] BLRect fitting(const double columns) const {
        return BLRect{20, 20, ttk::Theme::lane + PAD_X + ((columns + 0.5) * cw), 200};
    }

    void press_cell(const ttk::TextEdit *edit,
                    const double row,
                    const double column,
                    const double gutterWidth = 0.0,
                    const bool shift = false) {
        const double x = edit->box().x + gutterWidth + PAD_X + (column * cw) + 0.1;
        const double y = edit->box().y + PAD_Y + (row * lh) + (lh / 2.0);

        controls::click(canvas.root(), x, y, shift);
    }

    static void
    type_keys(ttk::TextEdit *edit, const int code, const int times, const bool ctrl = false, const bool shift = false) {
        for (int at = 0; at < times; ++at) {
            edit->key(key(code, ctrl, shift));
        }
    }
};

// A real press sends the key first, then the text. The key must not reach the root as a click.
TEST_F(TextEditTest, ASpacePressedLandsAtTheCaret) {
    ttk::TextEdit *edit = focused("first line\nsecond");

    edit->select(0, 0);

    EXPECT_TRUE(canvas.root().key(controls::key(ttk::Code::Space)));
    canvas.root().wrote(" ");

    EXPECT_EQ(edit->text(), " first line\nsecond");
}

TEST_F(TextEditTest, CtrlSpaceLeavesTheCaretWhereItIs) {
    ttk::TextEdit *edit = focused("first line\nsecond");

    edit->select(0, 0);

    EXPECT_TRUE(canvas.root().key(controls::key(ttk::Code::Space, true)));
    EXPECT_EQ(edit->caret(), 0U);
}

TEST_F(TextEditTest, AltTabTypesNothing) {
    ttk::TextEdit *edit = focused("ab");

    EXPECT_TRUE(edit->key(ttk::Key{.code = Code::Tab, .alt = true}));
    EXPECT_EQ(edit->text(), "ab");
}

TEST_F(TextEditTest, AKeyOnTheCogReachesTheCog) {
    const ttk::TextEdit *edit = make("abc", BOX, ttk::TextEdit::Cog::Shown);
    ttk::Widget *cog = edit->children().front().get();

    canvas.root().focus(cog);

    EXPECT_TRUE(canvas.root().key(controls::key(ttk::Code::Space)));
    EXPECT_TRUE(canvas.root().has_dismiss()) << "the editor swallowed the key that opens its menu";
    EXPECT_EQ(edit->text(), "abc");
}

TEST_F(TextEditTest, EscapeInTheEditorClosesItsMenu) {
    ttk::TextEdit *edit = make("abc", BOX, ttk::TextEdit::Cog::Shown);
    const BLRect cog = edit->children().front()->box();

    controls::click(canvas.root(), cog.x + (cog.w / 2.0), cog.y + (cog.h / 2.0));
    ASSERT_TRUE(canvas.root().has_dismiss());

    canvas.root().focus(edit);

    EXPECT_TRUE(canvas.root().key(controls::key(ttk::Code::Escape)));
    EXPECT_FALSE(canvas.root().has_dismiss());
}

TEST_F(TextEditTest, StartsEmptyAndEditable) {
    const ttk::TextEdit *edit = make();

    EXPECT_TRUE(edit->text().empty());
    EXPECT_TRUE(edit->editable());
    EXPECT_TRUE(edit->selection().empty());
}

TEST_F(TextEditTest, SetTextRemovesCarriageReturns) {
    ttk::TextEdit *edit = make();

    edit->set_text("one\r\ntwo\rthree\n");

    EXPECT_EQ(edit->text(), "one\ntwothree\n");
}

TEST_F(TextEditTest, SetTextDoesNotCallEdited) {
    ttk::TextEdit *edit = make();

    edit->set_text("quiet");

    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, SetTextMovesTheCaretToTheStart) {
    ttk::TextEdit *edit = focused("abc\ndef");

    edit->key(key(Code::End, true));
    edit->set_text("new\ntext");

    EXPECT_EQ(probe(edit), "|new\ntext");
}

TEST_F(TextEditTest, SetTextClearsTheHistory) {
    ttk::TextEdit *edit = focused();

    edit->wrote("typed");
    edit->set_text("fresh");
    edit->key(key('z', true));

    EXPECT_EQ(edit->text(), "fresh") << "undo reached past set_text";
}

TEST_F(TextEditTest, SetTextScrollsBackToTheTop) {
    ttk::TextEdit *edit = focused(numbered_lines(40));

    edit->key(key(Code::End, true));
    edit->set_text(numbered_lines(40));
    canvas.frame();
    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), 0U);
}

TEST_F(TextEditTest, SetTextRepaints) {
    ttk::TextEdit *edit = make("a");

    canvas.frame();
    edit->set_text("b");

    EXPECT_TRUE(canvas.root().dirty());
}

TEST_F(TextEditTest, WroteInsertsAndReportsTheWholeText) {
    ttk::TextEdit *edit = focused("ac");

    edit->key(key(Code::Right));
    edit->wrote("b");

    EXPECT_EQ(edit->text(), "abc");
    EXPECT_EQ(calls.texts, (std::vector<std::string>{"abc"}));
}

TEST_F(TextEditTest, WroteRemovesCarriageReturns) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a\r\nb");

    EXPECT_EQ(edit->text(), "a\nb");
}

TEST_F(TextEditTest, WroteReplacesTheSelection) {
    ttk::TextEdit *edit = focused("one\ntwo");

    edit->select_all();
    edit->wrote("x");

    EXPECT_EQ(edit->text(), "x");
}

TEST_F(TextEditTest, WroteMultiLineTextSplitsLines) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a\nb\nc");
    edit->key(key(Code::Up));

    EXPECT_EQ(probe(edit), "a\nb|\nc");
}

TEST_F(TextEditTest, SelectionIsEmptyWithoutOne) {
    ttk::TextEdit *edit = focused("text");

    edit->key(key(Code::End));

    EXPECT_EQ(edit->selection(), "");
}

TEST_F(TextEditTest, SelectAllSelectsEveryLine) {
    ttk::TextEdit *edit = make("one\ntwo\n");

    edit->select_all();

    EXPECT_EQ(edit->selection(), "one\ntwo\n");
}

TEST_F(TextEditTest, SelectAllLeavesTheCaretAtTheEnd) {
    ttk::TextEdit *edit = focused("one\ntwo");

    edit->select_all();
    edit->key(key(Code::Left, false, true));

    EXPECT_EQ(edit->selection(), "one\ntw");
}

TEST_F(TextEditTest, CtrlASelectsAll) {
    ttk::TextEdit *edit = focused("one\ntwo");

    EXPECT_TRUE(edit->key(key('a', true)));
    EXPECT_EQ(edit->selection(), "one\ntwo");
}

TEST_F(TextEditTest, RightCrossesALineBreak) {
    ttk::TextEdit *edit = focused("ab\ncd");

    type_keys(edit, Code::Right, 3);

    EXPECT_EQ(probe(edit), "ab\n|cd");
}

TEST_F(TextEditTest, LeftCrossesALineBreak) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End, true));
    type_keys(edit, Code::Left, 3);

    EXPECT_EQ(probe(edit), "ab|\ncd");
}

TEST_F(TextEditTest, LeftAndRightStepOverWholeCodePoints) {
    ttk::TextEdit *edit = focused("aé😀b");

    edit->key(key(Code::Right));
    edit->key(key(Code::Right));

    EXPECT_EQ(probe(edit), "aé|😀b");

    edit->set_text("aé😀b");
    edit->key(key(Code::End));
    edit->key(key(Code::Left));
    edit->key(key(Code::Left));

    EXPECT_EQ(probe(edit), "aé|😀b") << "Left did not step back over the whole emoji";
}

TEST_F(TextEditTest, LeftAtTheStartAndRightAtTheEndStay) {
    ttk::TextEdit *edit = focused("ab");

    EXPECT_TRUE(edit->key(key(Code::Left)));
    EXPECT_EQ(probe(edit), "|ab");

    edit->key(key(Code::End, true));

    EXPECT_TRUE(edit->key(key(Code::Right)));
    EXPECT_EQ(probe(edit), "|ab|");
}

TEST_F(TextEditTest, LeftCollapsesASelectionToItsStart) {
    ttk::TextEdit *edit = focused("abc\ndef");

    edit->select_all();
    edit->key(key(Code::Left));

    EXPECT_EQ(probe(edit), "|abc\ndef");
}

TEST_F(TextEditTest, RightCollapsesASelectionToItsEnd) {
    ttk::TextEdit *edit = focused("abcdef");

    type_keys(edit, Code::Right, 2, false, true);
    edit->key(key(Code::Right));

    EXPECT_EQ(probe(edit), "ab|cdef");
}

TEST_F(TextEditTest, CtrlRightMovesPastTheNextWord) {
    ttk::TextEdit *edit = focused("one two three");

    edit->key(key(Code::Right, true));
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "one two| three");
}

TEST_F(TextEditTest, CtrlRightFromSpacesBeforeABreakStopsAfterIt) {
    ttk::TextEdit *edit = focused("ab  \ncd");

    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "ab  \n|cd");
}

TEST_F(TextEditTest, CtrlLeftMovesToTheStartOfTheWord) {
    ttk::TextEdit *edit = focused("one two");

    edit->key(key(Code::End));
    edit->key(key(Code::Left, true));

    EXPECT_EQ(probe(edit), "one |two");
}

TEST_F(TextEditTest, CtrlLeftAtALineStartStopsAtTheEndOfTheLineAbove) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::Down));
    edit->key(key(Code::Home));
    edit->key(key(Code::Left, true));

    EXPECT_EQ(probe(edit), "ab|\ncd");
}

TEST_F(TextEditTest, CtrlShiftRightSelectsAWord) {
    ttk::TextEdit *edit = focused("naïve café");

    edit->key(key(Code::Right, true, true));

    EXPECT_EQ(edit->selection(), "naïve");
}

TEST_F(TextEditTest, CtrlRightAtALineEndStopsAfterTheBreak) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End));
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "ab\n|cd");
}

TEST_F(TextEditTest, RepeatedCtrlRightWalksPastEveryLineEnd) {
    ttk::TextEdit *edit = focused("ab\ncd\nef");

    type_keys(edit, Code::Right, 4, true);

    EXPECT_EQ(probe(edit), "ab\ncd\n|ef");
}

TEST_F(TextEditTest, CtrlRightInsideAWordGoesToItsEnd) {
    ttk::TextEdit *edit = focused("one two");

    edit->key(key(Code::Right));
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "one| two");
}

TEST_F(TextEditTest, CtrlRightSkipsPunctuationToTheEndOfTheNextWord) {
    ttk::TextEdit *edit = focused("ab, cd;\nef");

    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "ab, cd|;\nef");

    edit->set_text("ab;\ncd");
    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Right, true));

    EXPECT_EQ(probe(edit), "ab;\n|cd") << "punctuation before a break did not lead past it";
}

TEST_F(TextEditTest, CtrlRightAtTheEndOfTheTextStays) {
    ttk::TextEdit *edit = focused("ab");

    edit->key(key(Code::End));

    EXPECT_TRUE(edit->key(key(Code::Right, true)));
    EXPECT_EQ(probe(edit), "ab|");
}

TEST_F(TextEditTest, DownKeepsTheGoalColumnAcrossAShortLine) {
    ttk::TextEdit *edit = focused("abcdef\nab\nabcdef");

    type_keys(edit, Code::Right, 5);
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "abcdef\nab|\nabcdef");

    edit->set_text("abcdef\nab\nabcdef");
    type_keys(edit, Code::Right, 5);
    edit->key(key(Code::Down));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "abcdef\nab\nabcde|f");
}

TEST_F(TextEditTest, UpKeepsTheGoalColumnAcrossAShortLine) {
    ttk::TextEdit *edit = focused("abcdef\nab\nabcdef");

    edit->key(key(Code::End, true));
    edit->key(key(Code::Left));
    edit->key(key(Code::Up));
    edit->key(key(Code::Up));

    EXPECT_EQ(probe(edit), "abcde|f\nab\nabcdef");
}

TEST_F(TextEditTest, AHorizontalMoveResetsTheGoalColumn) {
    ttk::TextEdit *edit = focused("abcdef\nab\nabcdef");

    type_keys(edit, Code::Right, 5);
    edit->key(key(Code::Down));
    edit->key(key(Code::Left));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "abcdef\nab\na|bcdef");
}

TEST_F(TextEditTest, UpOnTheFirstRowGoesToTheStart) {
    ttk::TextEdit *edit = focused("abc\ndef");

    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Up));

    EXPECT_EQ(probe(edit), "|abc\ndef");
}

TEST_F(TextEditTest, DownOnTheLastRowGoesToTheEnd) {
    ttk::TextEdit *edit = focused("abc\ndef");

    edit->key(key(Code::Down));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "abc\ndef|");
}

TEST_F(TextEditTest, UpAndDownCountColumnsInCodePoints) {
    ttk::TextEdit *edit = focused("éé\nabc");

    edit->key(key(Code::End));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "éé\nab|c");
}

TEST_F(TextEditTest, UpAndDownExpandTabs) {
    ttk::TextEdit *edit = focused("\tx\nabcdef");

    edit->key(key(Code::End));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "\tx\nabcde|f") << "a tab did not count as four columns";
}

TEST_F(TextEditTest, HomeGoesToTheStartOfTheLine) {
    ttk::TextEdit *edit = focused("first\n    foo");

    edit->key(key(Code::Down));
    edit->key(key(Code::End));
    edit->key(key(Code::Home));

    EXPECT_EQ(probe(edit), "first\n|    foo");
}

TEST_F(TextEditTest, ShiftHomeAndShiftEndSelectToTheLineEdges) {
    ttk::TextEdit *edit = focused("one two");

    type_keys(edit, Code::Right, 3);
    edit->key(key(Code::End, false, true));

    EXPECT_EQ(edit->selection(), " two");

    edit->key(key(Code::Home, false, true));

    EXPECT_EQ(edit->selection(), "one");
}

TEST_F(TextEditTest, EndGoesToTheEndOfTheLine) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End));

    EXPECT_EQ(probe(edit), "ab|\ncd");
}

TEST_F(TextEditTest, CtrlHomeAndCtrlEndGoToEitherEndOfTheText) {
    ttk::TextEdit *edit = focused("ab\ncd\nef");

    edit->key(key(Code::Down));
    edit->key(key(Code::End, true));

    EXPECT_EQ(probe(edit), "ab\ncd\nef|");

    edit->key(key(Code::Home, true));

    EXPECT_EQ(probe(edit), "|ab\ncd\nef|");
}

TEST_F(TextEditTest, ShiftDownSelectsAcrossLines) {
    ttk::TextEdit *edit = focused("line one\nline two\nline three");

    edit->key(key(Code::Down, false, true));
    edit->key(key(Code::End, false, true));

    EXPECT_EQ(edit->selection(), "line one\nline two");
}

TEST_F(TextEditTest, ShiftUpSelectsBackwards) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End, true));
    edit->key(key(Code::Up, false, true));

    EXPECT_EQ(edit->selection(), "\ncd");
}

TEST_F(TextEditTest, CtrlShiftEndSelectsToTheEnd) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::Right));
    edit->key(key(Code::End, true, true));

    EXPECT_EQ(edit->selection(), "b\ncd");
}

TEST_F(TextEditTest, PageDownMovesAViewLessOneRow) {
    ttk::TextEdit *edit = focused(numbered_lines(40));
    const auto page = static_cast<std::size_t>(std::floor(view_height() / lh) - 1.0);

    edit->key(key(Code::Right));
    edit->key(key(Code::PageDown));

    EXPECT_EQ(probe(edit).find('|'), (page * 4) + 1) << "page of " << page << " rows";
}

TEST_F(TextEditTest, PageUpMovesBackAPage) {
    ttk::TextEdit *edit = focused(numbered_lines(40));

    edit->key(key(Code::PageDown));
    edit->key(key(Code::PageDown));
    edit->key(key(Code::PageUp));
    edit->key(key(Code::PageUp));

    EXPECT_EQ(probe(edit).find('|'), 0U);
}

TEST_F(TextEditTest, PageDownStopsAtTheLastRow) {
    ttk::TextEdit *edit = focused(numbered_lines(12));

    type_keys(edit, Code::PageDown, 4);

    EXPECT_EQ(probe(edit).find('|'), 11U * 4U);
}

TEST_F(TextEditTest, ShiftPageDownSelects) {
    ttk::TextEdit *edit = focused(numbered_lines(40));

    edit->key(key(Code::PageDown, false, true));

    EXPECT_FALSE(edit->selection().empty());
    EXPECT_TRUE(edit->selection().starts_with("L00\nL01\n"));
}

TEST_F(TextEditTest, ReturnInsertsALineBreak) {
    ttk::TextEdit *edit = focused("abcd");

    type_keys(edit, Code::Right, 2);

    EXPECT_TRUE(edit->key(key(Code::Return)));
    EXPECT_EQ(edit->text(), "ab\ncd");
    EXPECT_EQ(calls.texts.back(), "ab\ncd");
    EXPECT_EQ(probe(edit), "ab\n|cd");
}

TEST_F(TextEditTest, ReturnKeepsTheIndent) {
    ttk::TextEdit *edit = focused("  \tfoo");

    edit->key(key(Code::End));
    edit->key(key(Code::Return));

    EXPECT_EQ(edit->text(), "  \tfoo\n  \t");
}

TEST_F(TextEditTest, ReturnInsideTheIndentKeepsOnlyWhatIsBeforeTheCaret) {
    ttk::TextEdit *edit = focused("    foo");

    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Return));

    EXPECT_EQ(edit->text(), "  \n    foo");
}

TEST_F(TextEditTest, ReturnReplacesTheSelection) {
    ttk::TextEdit *edit = focused("abXYcd");

    type_keys(edit, Code::Right, 2);
    type_keys(edit, Code::Right, 2, false, true);
    edit->key(key(Code::Return));

    EXPECT_EQ(edit->text(), "ab\ncd");
}

TEST_F(TextEditTest, TabInsertsSpacesToTheNextStop) {
    ttk::TextEdit *edit = focused("ab");

    edit->key(key(Code::Tab));

    EXPECT_EQ(edit->text(), "    ab");

    edit->key(key(Code::End));

    EXPECT_TRUE(edit->key(key(Code::Tab)));
    EXPECT_EQ(edit->text(), "    ab  ");

    edit->key(key(Code::Tab));

    EXPECT_EQ(edit->text(), "    ab      ");
}

TEST_F(TextEditTest, TabCountsColumnsInCodePoints) {
    ttk::TextEdit *edit = focused("ééé");

    edit->key(key(Code::End));
    edit->key(key(Code::Tab));

    EXPECT_EQ(edit->text(), "ééé ");
}

TEST_F(TextEditTest, TabWithAModifierInsertsLikeTab) {
    ttk::TextEdit *edit = focused("ab");

    edit->select(0, 0);

    EXPECT_TRUE(edit->key(ttk::Key{.code = Code::Tab, .shift = true}));
    EXPECT_TRUE(edit->key(ttk::Key{.code = Code::Tab, .ctrl = true}));
    EXPECT_EQ(edit->text(), "        ab");
}

TEST_F(TextEditTest, ShiftTabStaysInTheEditor) {
    auto other = std::make_unique<ttk::TextEdit>();
    controls::mount(canvas, std::move(other), BLRect{20, 20, 100, 60});
    ttk::TextEdit *edit = make("ab", BLRect{20, 100, 200, 100});

    canvas.root().focus(edit);

    EXPECT_TRUE(canvas.root().key(ttk::Key{.code = Code::Tab, .shift = true}));
    EXPECT_EQ(canvas.root().focused(), edit);
}

TEST_F(TextEditTest, BackspaceJoinsALineWithTheOneAbove) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::Down));
    edit->key(key(Code::Home));
    edit->key(key(Code::Backspace));

    EXPECT_EQ(edit->text(), "abcd");
    EXPECT_EQ(probe(edit), "ab|cd");
}

TEST_F(TextEditTest, DeleteJoinsALineWithTheOneBelow) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End));
    edit->key(key(Code::Delete));

    EXPECT_EQ(edit->text(), "abcd");
    EXPECT_EQ(calls.texts.back(), "abcd");
}

TEST_F(TextEditTest, BackspaceAtTheStartDoesNothing) {
    ttk::TextEdit *edit = focused("ab");

    EXPECT_TRUE(edit->key(key(Code::Backspace)));
    EXPECT_TRUE(edit->key(key(Code::Backspace, true)));
    EXPECT_EQ(edit->text(), "ab");
    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, DeleteAtTheEndDoesNothing) {
    ttk::TextEdit *edit = focused("ab");

    edit->key(key(Code::End, true));

    EXPECT_TRUE(edit->key(key(Code::Delete)));
    EXPECT_TRUE(edit->key(key(Code::Delete, true)));
    EXPECT_EQ(edit->text(), "ab");
    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, BackspaceAndDeleteRemoveWholeCodePoints) {
    ttk::TextEdit *edit = focused("é😀x");

    edit->key(key(Code::Delete));

    EXPECT_EQ(edit->text(), "😀x");

    edit->key(key(Code::Right));
    edit->key(key(Code::Backspace));

    EXPECT_EQ(edit->text(), "x");
}

TEST_F(TextEditTest, BackspaceRemovesASelectionAcrossLines) {
    ttk::TextEdit *edit = focused("abc\ndef");

    edit->key(key(Code::Right));
    edit->key(key(Code::Down, false, true));
    edit->key(key(Code::Backspace));

    EXPECT_EQ(edit->text(), "aef");
}

TEST_F(TextEditTest, CtrlBackspaceAtALineStartRemovesOnlyTheBreak) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::Down));
    edit->key(key(Code::Home));
    edit->key(key(Code::Backspace, true));

    EXPECT_EQ(edit->text(), "abcd");
}

TEST_F(TextEditTest, CtrlBackspaceRemovesTheWordBefore) {
    ttk::TextEdit *edit = focused("one two");

    edit->key(key(Code::End));
    edit->key(key(Code::Backspace, true));

    EXPECT_EQ(edit->text(), "one ");
}

TEST_F(TextEditTest, CtrlDeleteRemovesTheWordAfter) {
    ttk::TextEdit *edit = focused("one two");

    edit->key(key(Code::Delete, true));

    EXPECT_EQ(edit->text(), " two");
}

TEST_F(TextEditTest, CtrlDeleteFromSpacesTakesTheBreak) {
    ttk::TextEdit *edit = focused("ab \ncd");

    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Delete, true));

    EXPECT_EQ(edit->text(), "abcd");
}

TEST_F(TextEditTest, CtrlDeleteAtALineEndJoinsTheLines) {
    ttk::TextEdit *edit = focused("ab\ncd");

    edit->key(key(Code::End));
    edit->key(key(Code::Delete, true));

    EXPECT_EQ(probe(edit), "ab|cd");
}

TEST_F(TextEditTest, CtrlCIsConsumedAndChangesNothing) {
    ttk::TextEdit *edit = focused("copy");

    edit->select_all();

    EXPECT_TRUE(edit->key(key('c', true)));
    EXPECT_EQ(edit->text(), "copy");
    EXPECT_EQ(edit->selection(), "copy");
    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, CtrlXRemovesTheSelection) {
    ttk::TextEdit *edit = focused("cut\nthis");

    edit->key(key(Code::Down, false, true));

    EXPECT_TRUE(edit->key(key('x', true)));
    EXPECT_EQ(edit->text(), "this");
    EXPECT_EQ(calls.texts, (std::vector<std::string>{"this"}));
}

TEST_F(TextEditTest, CtrlXWithoutASelectionChangesNothing) {
    ttk::TextEdit *edit = focused("keep");

    EXPECT_TRUE(edit->key(key('x', true)));
    EXPECT_EQ(edit->text(), "keep");
    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, CtrlVIsConsumed) {
    ttk::TextEdit *edit = focused("paste");

    EXPECT_TRUE(edit->key(key('v', true)));
}

TEST_F(TextEditTest, EveryOtherKeyIsConsumedAndDoesNothing) {
    ttk::TextEdit *edit = focused("abc");

    EXPECT_TRUE(edit->key(key('q')));
    EXPECT_TRUE(edit->key(key(Code::F1)));
    EXPECT_TRUE(edit->key(key(Code::Escape)));
    EXPECT_TRUE(edit->key(key('q', true)));
    EXPECT_EQ(edit->text(), "abc");
}

TEST_F(TextEditTest, AKeyItPassesGoesOnUntouched) {
    ttk::TextEdit *edit = focused("abc");

    edit->pass_keys([](const ttk::Key &pressed) { return pressed.ctrl && pressed.code == 'a'; });

    EXPECT_FALSE(edit->key(key('a', true)));
    EXPECT_TRUE(edit->key(key('q', true)));
    EXPECT_EQ(edit->selected().from, edit->selected().to) << "a passed Ctrl+A still selected";
}

TEST_F(TextEditTest, UndoTakesBackAnEdit) {
    ttk::TextEdit *edit = focused("abc");

    edit->key(key(Code::End));
    edit->key(key(Code::Backspace));

    EXPECT_TRUE(edit->key(key('z', true)));
    EXPECT_EQ(edit->text(), "abc");
    EXPECT_EQ(calls.texts.back(), "abc") << "undo did not report its edit";
}

TEST_F(TextEditTest, UndoRestoresTheCaret) {
    ttk::TextEdit *edit = focused("abc");

    edit->key(key(Code::End));
    edit->key(key(Code::Backspace));
    edit->key(key(Code::Home));
    edit->key(key('z', true));

    EXPECT_EQ(probe(edit), "abc|");
}

TEST_F(TextEditTest, UndoRestoresTheSelection) {
    ttk::TextEdit *edit = focused("abc\ndef");

    edit->select_all();
    edit->key(key(Code::Backspace));
    edit->key(key('z', true));

    EXPECT_EQ(edit->selection(), "abc\ndef");
}

TEST_F(TextEditTest, ARunOfTypingUndoesAsOneStep) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a");
    edit->wrote("b");
    edit->wrote("c");
    edit->key(key('z', true));

    EXPECT_TRUE(edit->text().empty());
}

TEST_F(TextEditTest, ACaretMoveEndsTheRunOfTyping) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a");
    edit->wrote("b");
    edit->key(key(Code::Left));
    edit->key(key(Code::Right));
    edit->wrote("c");
    edit->key(key('z', true));

    EXPECT_EQ(edit->text(), "ab");

    edit->key(key('z', true));

    EXPECT_TRUE(edit->text().empty());
}

TEST_F(TextEditTest, CtrlYRedoes) {
    ttk::TextEdit *edit = focused();

    edit->wrote("abc");
    edit->key(key('z', true));

    EXPECT_TRUE(edit->key(key('y', true)));
    EXPECT_EQ(edit->text(), "abc");
    EXPECT_EQ(calls.texts.back(), "abc");
}

TEST_F(TextEditTest, CtrlShiftZRedoes) {
    ttk::TextEdit *edit = focused();

    edit->wrote("abc");
    edit->key(key('z', true));

    EXPECT_TRUE(edit->key(key('z', true, true)));
    EXPECT_EQ(edit->text(), "abc");
}

TEST_F(TextEditTest, ANewEditClearsRedo) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a");
    edit->key(key('z', true));
    edit->wrote("b");
    edit->key(key('y', true));

    EXPECT_EQ(edit->text(), "b");
}

TEST_F(TextEditTest, UndoWithNothingToUndoDoesNothing) {
    ttk::TextEdit *edit = focused("abc");

    EXPECT_TRUE(edit->key(key('z', true)));
    EXPECT_TRUE(edit->key(key('y', true)));
    EXPECT_EQ(edit->text(), "abc");
    EXPECT_TRUE(calls.texts.empty());
}

TEST_F(TextEditTest, UndoKeepsAtMost256Steps) {
    ttk::TextEdit *edit = focused();
    constexpr int STEPS = 300;
    constexpr std::size_t KEPT = 256;

    for (int at = 0; at < STEPS; ++at) {
        edit->wrote("x");
        edit->key(key(Code::Left));
        edit->key(key(Code::Right));
    }

    for (int at = 0; at < STEPS; ++at) {
        edit->key(key('z', true));
    }

    EXPECT_EQ(edit->text(), std::string(STEPS - KEPT, 'x'));
}

TEST_F(TextEditTest, UndoOfCutAndReturnAndTab) {
    ttk::TextEdit *edit = focused("ab");

    edit->key(key(Code::End));
    edit->key(key(Code::Return));
    edit->key(key(Code::Tab));
    edit->key(key('a', true));
    edit->key(key('x', true));

    ASSERT_TRUE(edit->text().empty());

    edit->key(key('z', true));

    EXPECT_EQ(edit->text(), "ab\n    ");

    edit->key(key('z', true));

    EXPECT_EQ(edit->text(), "ab\n");

    edit->key(key('z', true));

    EXPECT_EQ(edit->text(), "ab");
}

TEST_F(TextEditTest, ReadOnlyIgnoresEveryEdit) {
    ttk::TextEdit *edit = focused("fixed");

    edit->wrote("x");
    edit->read_only();

    EXPECT_FALSE(edit->editable());

    edit->wrote("y");
    edit->key(key(Code::End));
    edit->key(key(Code::Backspace));
    edit->key(key(Code::Home));
    edit->key(key(Code::Delete));
    edit->key(key('v', true));
    edit->key(key('z', true));
    edit->select_all();
    edit->key(key('x', true));
    edit->key(key(Code::Backspace, true));

    EXPECT_EQ(edit->text(), "xfixed");
    EXPECT_EQ(calls.texts.size(), 1U);
}

TEST_F(TextEditTest, ReturnWhileReadOnlyKeepsTheSelection) {
    ttk::TextEdit *edit = focused("first line\nsecond");

    edit->read_only();
    edit->select(0, 5);

    EXPECT_TRUE(canvas.root().key(key(Code::Return)));
    EXPECT_EQ(edit->selection(), "first");
}

TEST_F(TextEditTest, ReadOnlyTakesReturnAndTabAndChangesNothing) {
    ttk::TextEdit *edit = focused("fixed");

    edit->read_only();

    EXPECT_TRUE(edit->key(key(Code::Return)));
    EXPECT_TRUE(edit->key(key(Code::Tab)));
    EXPECT_EQ(edit->text(), "fixed");
}

TEST_F(TextEditTest, ReadOnlyStillSelectsAndCopies) {
    ttk::TextEdit *edit = focused("one two");

    edit->read_only();
    edit->key(key(Code::Right, true, true));

    EXPECT_EQ(edit->selection(), "one");
    EXPECT_TRUE(edit->key(key('c', true)));
    EXPECT_TRUE(edit->key(key('a', true)));
    EXPECT_EQ(edit->selection(), "one two");
}

TEST_F(TextEditTest, ReadOnlyDoesNotBlink) {
    ttk::TextEdit *edit = focused("fixed");

    edit->read_only();

    EXPECT_FALSE(edit->advance(5.0));
}

TEST_F(TextEditTest, ReadOnlyReturnsTheEditor) {
    ttk::TextEdit *edit = make();

    EXPECT_EQ(edit->read_only(), edit);
    EXPECT_EQ(edit->numbered(), edit);
    EXPECT_EQ(edit->wrapped(), edit);
    EXPECT_EQ(edit->placeholder("p"), edit);
}

TEST_F(TextEditTest, AdvanceStopsWithoutFocus) {
    ttk::TextEdit *edit = make("abc");

    EXPECT_FALSE(edit->advance(1.0));
}

TEST_F(TextEditTest, FocusWakesTheCaret) {
    ttk::TextEdit *edit = make("abc");

    canvas.root().advance(0.0);
    ASSERT_FALSE(canvas.root().busy());

    canvas.root().focus(edit);

    EXPECT_TRUE(canvas.root().busy());
}

TEST_F(TextEditTest, LosingFocusKeepsTheSelection) {
    ttk::TextEdit *edit = focused("keep me");

    edit->select_all();
    canvas.root().focus(nullptr);

    EXPECT_EQ(edit->selection(), "keep me");
}

TEST_F(TextEditTest, NaturalSizeIs240By180UnlessFixed) {
    ttk::TextEdit edit;

    EXPECT_DOUBLE_EQ(edit.natural_width(tests::fonts()), 240.0);
    EXPECT_DOUBLE_EQ(edit.natural_height(tests::fonts(), 100.0), 180.0);

    edit.fixedWidth = 50.0;
    edit.fixedHeight = 60.0;

    EXPECT_DOUBLE_EQ(edit.natural_width(tests::fonts()), 50.0);
    EXPECT_DOUBLE_EQ(edit.natural_height(tests::fonts(), 100.0), 60.0);
}

TEST_F(TextEditTest, PaintsItsOwnFocus) {
    const ttk::TextEdit edit;

    EXPECT_TRUE(edit.paints_focus());
    EXPECT_TRUE(edit.takes_focus());
}

TEST_F(TextEditTest, PressFocusesAndPlacesTheCaretAtTheCell) {
    ttk::TextEdit *edit = make("first\nsecond\nthird");

    press_cell(edit, 1, 3);

    EXPECT_EQ(canvas.root().focused(), edit);
    EXPECT_EQ(probe(edit), "first\nsec|ond\nthird");
}

TEST_F(TextEditTest, PressRoundsToTheNearestColumn) {
    ttk::TextEdit *edit = make("abcdef");

    press_cell(edit, 0, 2.6);

    EXPECT_EQ(probe(edit), "abc|def");
}

TEST_F(TextEditTest, PressPastTheEndOfARowGoesToItsEnd) {
    ttk::TextEdit *edit = make("ab\ncdef");

    press_cell(edit, 0, 20);

    EXPECT_EQ(probe(edit), "ab|\ncdef");
}

TEST_F(TextEditTest, PressBelowTheLastRowGoesToTheLastRow) {
    ttk::TextEdit *edit = make("ab\ncd");

    press_cell(edit, 6, 1);

    EXPECT_EQ(probe(edit), "ab\nc|d");
}

TEST_F(TextEditTest, PressLeftOfTheTextGoesToTheFirstColumn) {
    ttk::TextEdit *edit = make("ab\ncd");
    const double y = edit->box().y + PAD_Y + lh + 2.0;

    controls::click(canvas.root(), edit->box().x + 2.0, y);

    EXPECT_EQ(probe(edit), "ab\n|cd");
}

TEST_F(TextEditTest, PressOnATabSnapsToItsNearerSide) {
    ttk::TextEdit *edit = make("\tab");

    press_cell(edit, 0, 1);

    EXPECT_EQ(probe(edit), "|\tab");

    edit->set_text("\tab");
    press_cell(edit, 0, 3);

    EXPECT_EQ(probe(edit), "\t|ab");
}

TEST_F(TextEditTest, PressCountsMultiByteCharactersAsOneColumn) {
    ttk::TextEdit *edit = make("éйé");

    press_cell(edit, 0, 2);

    EXPECT_EQ(probe(edit), "éй|é");
}

TEST_F(TextEditTest, PressInANumberedEditorAllowsForTheGutter) {
    ttk::TextEdit *edit = make("abcdef\nline");

    edit->numbered();
    canvas.frame();
    press_cell(edit, 0, 2, gutter(2));

    EXPECT_EQ(probe(edit), "ab|cdef\nline");
}

TEST_F(TextEditTest, TheGutterWidensForMoreDigits) {
    const std::string text = numbered_lines(10) + "\n" + std::string(90, '\n');
    ttk::TextEdit *edit = make(text);

    edit->numbered();
    canvas.frame();
    press_cell(edit, 0, 1, gutter(101));

    EXPECT_EQ(probe(edit).find('|'), 1U) << "the gutter is not three digits wide";
}

TEST_F(TextEditTest, ShiftPressExtendsTheSelection) {
    const ttk::TextEdit *edit = focused("first\nsecond");

    press_cell(edit, 1, 3, 0.0, true);

    EXPECT_EQ(edit->selection(), "first\nsec");
}

TEST_F(TextEditTest, DragSelectsAcrossLines) {
    const ttk::TextEdit *edit = make("first\nsecond\nthird");
    const double left = edit->box().x + PAD_X + 0.1;
    const double top = edit->box().y + PAD_Y + (lh / 2.0);

    controls::sweep(canvas.root(), left + (2 * cw), top, left + (3 * cw), top + (2 * lh));

    EXPECT_EQ(edit->selection(), "rst\nsecond\nthi");
}

TEST_F(TextEditTest, DoubleClickSelectsAWord) {
    const ttk::TextEdit *edit = make("alpha beta gamma");

    canvas.root().set_now(1.0);
    press_cell(edit, 0, 7);
    canvas.root().set_now(1.2);
    press_cell(edit, 0, 7);

    EXPECT_EQ(edit->selection(), "beta");
}

TEST_F(TextEditTest, TripleClickSelectsTheLineWithItsBreak) {
    const ttk::TextEdit *edit = make("alpha beta\nnext");

    for (const double now : {1.0, 1.1, 1.2}) {
        canvas.root().set_now(now);
        press_cell(edit, 0, 7);
    }

    EXPECT_EQ(edit->selection(), "alpha beta\n");
}

TEST_F(TextEditTest, TripleClickOnTheLastLineSelectsToTheEnd) {
    const ttk::TextEdit *edit = make("alpha\nlast line");

    for (const double now : {1.0, 1.1, 1.2}) {
        canvas.root().set_now(now);
        press_cell(edit, 1, 2);
    }

    EXPECT_EQ(edit->selection(), "last line");
}

TEST_F(TextEditTest, AFourthClickStartsOver) {
    const ttk::TextEdit *edit = make("alpha beta\nnext");

    for (const double now : {1.0, 1.1, 1.2, 1.3}) {
        canvas.root().set_now(now);
        press_cell(edit, 0, 7);
    }

    EXPECT_TRUE(edit->selection().empty());
}

TEST_F(TextEditTest, ASlowSecondClickIsASingleClick) {
    const ttk::TextEdit *edit = make("alpha beta gamma");

    canvas.root().set_now(1.0);
    press_cell(edit, 0, 7);
    canvas.root().set_now(1.5);
    press_cell(edit, 0, 7);

    EXPECT_TRUE(edit->selection().empty());
}

TEST_F(TextEditTest, AFarSecondClickIsASingleClick) {
    const ttk::TextEdit *edit = make("alpha beta gamma");

    canvas.root().set_now(1.0);
    press_cell(edit, 0, 7);
    canvas.root().set_now(1.1);
    press_cell(edit, 0, 8);

    ASSERT_GE(cw, 4.0) << "a column is too narrow to be a far click";
    EXPECT_TRUE(edit->selection().empty());
}

TEST_F(TextEditTest, DragAfterADoubleClickKeepsTheWord) {
    const ttk::TextEdit *edit = make("alpha beta gamma");
    const double x = edit->box().x + PAD_X + (7 * cw) + 0.1;
    const double y = edit->box().y + PAD_Y + (lh / 2.0);

    canvas.root().set_now(1.0);
    controls::click(canvas.root(), x, y);
    canvas.root().set_now(1.1);
    controls::sweep(canvas.root(), x, y, x + (8 * cw), y);

    EXPECT_EQ(edit->selection(), "beta");
}

TEST_F(TextEditTest, DisabledEditorRefusesThePress) {
    ttk::TextEdit *edit = make("off");

    edit->set_enabled(false);

    EXPECT_FALSE(edit->press(ttk::Pointer{.x = 40.0, .y = 40.0}));
}

TEST_F(TextEditTest, UnattachedEditorRefusesThePress) {
    ttk::TextEdit edit;

    EXPECT_FALSE(edit.press(ttk::Pointer{.x = 1.0, .y = 1.0}));
}

TEST_F(TextEditTest, WheelScrollsThreeRowsPerNotch) {
    ttk::TextEdit *edit = make(numbered_lines(40));

    canvas.root().wheel(-1.0, 100.0, 100.0);
    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), 3U * 4U);
}

TEST_F(TextEditTest, WheelStopsAtTheTop) {
    ttk::TextEdit *edit = make(numbered_lines(40));

    EXPECT_TRUE(edit->wheel(5.0, ttk::Pointer{.x = 100.0, .y = 100.0}));

    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), 0U);
}

TEST_F(TextEditTest, WheelStopsAtTheBottom) {
    ttk::TextEdit *edit = make(numbered_lines(40));
    const double farthest = (40.0 * lh) - view_height();

    edit->wheel(-100.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    press_cell(edit, 0, 0);

    const auto row = static_cast<std::size_t>(std::floor(((lh / 2.0) + farthest) / lh));

    EXPECT_EQ(probe(edit).find('|'), row * 4U);
}

TEST_F(TextEditTest, WheelLeavesTheScrollToTheParentWhenEverythingFits) {
    ttk::TextEdit *edit = make("short");

    EXPECT_FALSE(edit->wheel(-1.0, ttk::Pointer{.x = 100.0, .y = 100.0}));
    EXPECT_FALSE(edit->wheel(-1.0, ttk::Pointer{.x = 100.0, .y = 100.0, .shift = true}));
}

TEST_F(TextEditTest, ShiftWheelScrollsSideways) {
    ttk::TextEdit *edit = make(std::string(200, 'a'));

    EXPECT_TRUE(edit->wheel(-1.0, ttk::Pointer{.x = 100.0, .y = 100.0, .shift = true}));

    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), 3U);
}

TEST_F(TextEditTest, WrappedEditorDoesNotScrollSideways) {
    ttk::TextEdit *edit = make(std::string(200, 'a'));

    edit->wrapped();
    canvas.frame();

    EXPECT_FALSE(edit->wheel(-1.0, ttk::Pointer{.x = 100.0, .y = 100.0, .shift = true}));
    EXPECT_FALSE(edit->wheel_sideways(1.0, ttk::Pointer{.x = 100.0, .y = 100.0}));
}

TEST_F(TextEditTest, ASidewaysWheelScrollsThreeColumnsPerNotch) {
    ttk::TextEdit *edit = make(std::string(200, 'a'));

    canvas.root().wheel(0.0, 1.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), 3U);
}

TEST_F(TextEditTest, ATouchpadScrollsDownAndSidewaysAtOnce) {
    std::string text;

    for (int line = 0; line < 40; ++line) {
        text += std::string(200, 'a') + '\n';
    }

    ttk::TextEdit *edit = make(text);

    canvas.root().wheel(-1.0, 1.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), (3U * 201U) + 3U);
}

TEST_F(TextEditTest, ASidewaysWheelGoesToTheParentWhenEverythingFits) {
    ttk::TextEdit *edit = make("short");

    EXPECT_FALSE(edit->wheel_sideways(1.0, ttk::Pointer{.x = 100.0, .y = 100.0}));
}

TEST_F(TextEditTest, MovingTheCaretDownScrollsItIntoView) {
    ttk::TextEdit *edit = focused(numbered_lines(40));

    edit->key(key(Code::End, true));
    press_cell(edit, 0, 0);

    const double scrolled = (40.0 * lh) - view_height();
    const auto row = static_cast<std::size_t>(std::floor(((lh / 2.0) + scrolled) / lh));

    EXPECT_EQ(probe(edit).find('|'), row * 4U);
}

TEST_F(TextEditTest, MovingTheCaretRightScrollsItIntoView) {
    ttk::TextEdit *edit = focused(std::string(200, 'a'));

    edit->key(key(Code::End));
    press_cell(edit, 0, 0);

    const double scrolled = (202.0 * cw) - text_width();
    const auto column = static_cast<std::size_t>(std::round((0.1 + scrolled) / cw));

    EXPECT_EQ(probe(edit).find('|'), column);
}

TEST_F(TextEditTest, ThumbDragScrollsWithoutTakingFocus) {
    ttk::TextEdit *edit = make(numbered_lines(40));
    const double lane = edit->box().x + edit->box().w - 5.0;
    const double from = edit->box().y + PAD_Y + 4.0;
    constexpr double MOVED = 20.0;

    controls::sweep(canvas.root(), lane, from, lane, from + MOVED);

    EXPECT_EQ(canvas.root().focused(), nullptr) << "a press on the scroll bar focused the editor";

    const double whole = 40.0 * lh;
    const double scrolled = std::min(MOVED * whole / view_height(), whole - view_height());
    const auto row = static_cast<std::size_t>(std::floor(((lh / 2.0) + scrolled) / lh));

    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), row * 4U);
}

TEST_F(TextEditTest, ThePressOnTheLaneIsTextWhenNothingScrolls) {
    ttk::TextEdit *edit = make("short");

    controls::click(canvas.root(), edit->box().x + edit->box().w - 5.0, edit->box().y + PAD_Y + 4.0);

    EXPECT_EQ(canvas.root().focused(), edit);
}

TEST_F(TextEditTest, RailDragScrollsSidewaysWithoutTakingFocus) {
    ttk::TextEdit *edit = make(std::string(200, 'a'));
    const double y = edit->box().y + edit->box().h - 4.0;
    const double from = edit->box().x + PAD_X + 10.0;
    constexpr double MOVED = 30.0;

    controls::sweep(canvas.root(), from, y, from + MOVED, y);

    EXPECT_EQ(canvas.root().focused(), nullptr);

    const double room = text_width();
    const double farthest = (202.0 * cw) - room;
    const double scrolled = std::min(MOVED * (room + farthest) / room, farthest);
    const auto column = static_cast<std::size_t>(std::round((0.1 + scrolled) / cw));

    press_cell(edit, 0, 0);

    EXPECT_EQ(probe(edit).find('|'), column);
}

TEST_F(TextEditTest, CursorIsTheArrowOverTheBarsAndTheGutter) {
    ttk::TextEdit *edit = make(numbered_lines(40) + std::string(200, 'a'));

    edit->numbered();
    canvas.frame();

    const BLRect &box = edit->box();

    EXPECT_EQ(edit->cursor_at(box.x + box.w - 4.0, box.y + 50.0), ttk::Cursor::Default);
    EXPECT_EQ(edit->cursor_at(box.x + 4.0, box.y + 50.0), ttk::Cursor::Default);
    EXPECT_EQ(edit->cursor_at(box.x + gutter(40) + 40.0, box.y + box.h - 3.0), ttk::Cursor::Default);
    EXPECT_EQ(edit->cursor_at(box.x + gutter(40) + 40.0, box.y + 50.0), ttk::Cursor::Text);
}

TEST_F(TextEditTest, CursorIsTextEverywhereWhenNothingScrolls) {
    const ttk::TextEdit *edit = make("short");
    const BLRect &box = edit->box();

    EXPECT_EQ(edit->cursor_at(box.x + box.w - 4.0, box.y + 50.0), ttk::Cursor::Text);
    EXPECT_EQ(edit->cursor_at(box.x + 4.0, box.y + box.h - 3.0), ttk::Cursor::Text);
}

TEST_F(TextEditTest, WrappingBreaksAfterTheLastSpaceThatFits) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd", fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "aaaa bbbb |cccc dddd");
}

TEST_F(TextEditTest, WrappingBreaksAtTheEdgeWithoutASpace) {
    ttk::TextEdit *edit = focused(std::string(15, 'a'), fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit).find('|'), 10U);
}

TEST_F(TextEditTest, WrappingCountsMultiByteCharacters) {
    std::string text;

    for (int at = 0; at < 12; ++at) {
        text += "é";
    }

    ttk::TextEdit *edit = focused(text, fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit).find('|'), 20U) << "the break was not after ten characters";
}

TEST_F(TextEditTest, WrappedHomeAndEndGoToTheEdgesOfTheWholeLine) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd", fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::Down));
    type_keys(edit, Code::Right, 2);
    edit->key(key(Code::Home));

    EXPECT_EQ(probe(edit), "|aaaa bbbb cccc dddd");

    edit->set_text("aaaa bbbb cccc dddd");
    edit->key(key(Code::End));

    EXPECT_EQ(probe(edit), "aaaa bbbb cccc dddd|");
}

TEST_F(TextEditTest, TypingRewrapsTheLine) {
    ttk::TextEdit *edit = focused("aaaa", fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::End));
    edit->wrote(" bbbb cccc");
    edit->key(key(Code::Home, true));
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "aaaa bbbb |cccc");
}

TEST_F(TextEditTest, WrapFollowsTheWidth) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd", fitting(10));

    edit->wrapped();
    canvas.frame();

    auto *holder = static_cast<controls::Holder *>(edit->parent());

    holder->spot = fitting(15);
    canvas.root().relayout();
    canvas.frame();
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "aaaa bbbb cccc |dddd");
}

TEST_F(TextEditTest, UnwrappingMakesEachLineOneRow) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd", fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->wrapped(false);
    canvas.frame();
    edit->key(key(Code::Down));

    EXPECT_EQ(probe(edit), "aaaa bbbb cccc dddd|");
    EXPECT_TRUE(edit->wheel(-1.0, ttk::Pointer{.x = 30.0, .y = 30.0, .shift = true}))
            << "the unwrapped line did not scroll sideways";
}

TEST_F(TextEditTest, UnwrappingKeepsTheCaretOnItsCharacter) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd", fitting(10));

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::Down));
    edit->key(key(Code::Right));
    edit->wrapped(false);
    canvas.frame();
    edit->key(key(Code::Home, false, true));

    EXPECT_EQ(edit->selection(), "aaaa bbbb c") << "Home stopped at the start of a wrapped row";
}

TEST_F(TextEditTest, PageDownCountsWrappedRows) {
    std::string text;

    for (int at = 0; at < 20; ++at) {
        text += "aaaa bbbb ";
    }

    const BLRect spot = fitting(10);
    ttk::TextEdit *edit = focused(text, spot);
    const auto page = static_cast<std::size_t>(std::floor(view_height(spot) / lh) - 1.0);

    edit->wrapped();
    canvas.frame();
    edit->key(key(Code::PageDown));

    EXPECT_EQ(probe(edit).find('|'), page * 10U);
}

TEST_F(TextEditTest, NumberedGutterIsPaintedSunken) {
    ttk::TextEdit *edit = make("one\ntwo");
    const int x = static_cast<int>(edit->box().x + 4.0);
    const int y = static_cast<int>(edit->box().y + (edit->box().h / 2.0));

    canvas.full();

    EXPECT_EQ(canvas.at(x, y), ttk::Theme::palette().field.value);

    edit->numbered();
    canvas.frame();

    EXPECT_EQ(canvas.at(x, y), ttk::Theme::palette().sunken.value);
}

TEST_F(TextEditTest, OnlyTheFirstRowOfAWrappedLineIsNumbered) {
    ttk::TextEdit *edit = focused("aaaa bbbb cccc dddd eeee", fitting(10));

    edit->wrapped();
    edit->numbered();
    canvas.frame();

    const BLRect &box = edit->box();
    const auto gutterBox = [&](const int row) {
        return BLRectI{static_cast<int>(box.x + 2.0),
                       static_cast<int>(box.y + PAD_Y + (row * lh) + 3.0),
                       static_cast<int>(gutter(1) - 4.0),
                       static_cast<int>(lh - 6.0)};
    };
    const BLRgba32 sunken = ttk::Theme::palette().sunken;
    const auto inked = [&](const int row) {
        const BLRectI area = gutterBox(row);

        return (area.w * area.h) - controls::count_near(canvas, area, sunken, 0);
    };

    EXPECT_GT(inked(0), 0) << "the first row carries no number";
    EXPECT_EQ(inked(1), 0) << "a continuation row was numbered";
}

TEST_F(TextEditTest, PlaceholderShowsOnlyWhileEmpty) {
    ttk::TextEdit *edit = make();
    const BLRectI area{25, 25, 300, 30};

    canvas.full();

    const std::vector<std::uint32_t> bare = controls::pixels_in(canvas, area);

    edit->placeholder("Nothing here yet");
    edit->invalidate();
    canvas.frame();

    EXPECT_NE(bare, controls::pixels_in(canvas, area));

    edit->set_text("x");
    canvas.frame();

    const std::vector<std::uint32_t> typed = controls::pixels_in(canvas, area);

    edit->placeholder("");
    edit->invalidate();
    canvas.frame();

    EXPECT_EQ(typed, controls::pixels_in(canvas, area));
}

TEST_F(TextEditTest, FocusedEditorIsOutlinedInTheAccent) {
    ttk::TextEdit *edit = make("abc");
    const int x = static_cast<int>(edit->box().x + (edit->box().w / 2.0));
    const int y = static_cast<int>(edit->box().y);
    const ttk::Theme::Palette &palette = ttk::Theme::palette();

    canvas.full();

    EXPECT_EQ(canvas.at(x, y), palette.border.value);

    canvas.root().focus(edit);
    canvas.frame();

    EXPECT_EQ(canvas.at(x, y), palette.accent.value);
}

TEST_F(TextEditTest, CaretIsDrawnAtTheStartOfAnEmptyFocusedEditor) {
    const ttk::TextEdit *edit = focused();
    const int x = static_cast<int>(edit->box().x + PAD_X);
    const int y = static_cast<int>(edit->box().y + PAD_Y + (lh / 2.0));

    EXPECT_EQ(canvas.at(x, y), ttk::Theme::palette().accent.value);
}

TEST_F(TextEditTest, CaretBlinksAtTheTimeItSleptUntil) {
    // 0.58 + 0.53 rounds to a sum that is less than 0.53 past 0.58.
    constexpr double FOCUSED_AT = 0.58;
    constexpr double BLINK = 0.53;

    canvas.root().set_now(FOCUSED_AT);

    const ttk::TextEdit *edit = focused();
    const int x = static_cast<int>(edit->box().x + PAD_X);
    const int y = static_cast<int>(edit->box().y + PAD_Y + (lh / 2.0));

    canvas.frame_at(FOCUSED_AT);
    ASSERT_EQ(canvas.at(x, y), ttk::Theme::palette().accent.value);

    canvas.frame_at(FOCUSED_AT + BLINK);

    EXPECT_NE(canvas.at(x, y), ttk::Theme::palette().accent.value) << "the caret was still shown at its wake time";
}

TEST_F(TextEditTest, ReadOnlyEditorShowsNoCaret) {
    ttk::TextEdit *edit = make();

    edit->read_only();
    canvas.root().focus(edit);
    canvas.frame();

    const int x = static_cast<int>(edit->box().x + PAD_X);
    const int y = static_cast<int>(edit->box().y + PAD_Y + (lh / 2.0));

    EXPECT_NE(canvas.at(x, y), ttk::Theme::palette().accent.value);
}

TEST_F(TextEditTest, CaretRowIsTintedWhileFocused) {
    ttk::TextEdit *edit = make("ab\ncd");
    const int x = static_cast<int>(edit->box().x + 200.0);
    const auto rowY = [&](const int row) { return static_cast<int>(edit->box().y + PAD_Y + (row * lh) + 2.0); };
    const std::uint32_t field = ttk::Theme::palette().field.value;

    canvas.full();

    EXPECT_EQ(canvas.at(x, rowY(0)), field);

    canvas.root().focus(edit);
    canvas.frame();

    EXPECT_NE(canvas.at(x, rowY(0)), field) << "the caret's row is not tinted";
    EXPECT_EQ(canvas.at(x, rowY(1)), field) << "another row was tinted";
}

TEST_F(TextEditTest, SelectionIsTintedAndLighterWithoutFocus) {
    ttk::TextEdit *edit = focused("abcdef\nabcdef");
    const int x = static_cast<int>(edit->box().x + PAD_X + (cw * 0.5));
    const int y = static_cast<int>(edit->box().y + PAD_Y + 1.0);
    const ttk::Theme::Palette &palette = ttk::Theme::palette();

    edit->select_all();
    canvas.frame();

    const std::uint32_t focusedTint = canvas.at(x, y);

    canvas.root().focus(nullptr);
    canvas.frame();

    const std::uint32_t restingTint = canvas.at(x, y);

    edit->key(key(Code::Right));
    canvas.frame();

    EXPECT_EQ(canvas.at(x, y), palette.field.value) << "a collapsed selection is still tinted";
    EXPECT_NE(restingTint, palette.field.value) << "the selection vanished with focus";
    EXPECT_LT(controls::distance(focusedTint, palette.accent.value),
              controls::distance(restingTint, palette.accent.value))
            << "the selection is not stronger while focused";
}

TEST_F(TextEditTest, ThumbIsDrawnOnlyWhenTheTextScrolls) {
    ttk::TextEdit *edit = make("short");
    const int x = static_cast<int>(edit->box().x + edit->box().w - ttk::Theme::lane + 5.0);
    const int y = static_cast<int>(edit->box().y + PAD_Y + 6.0);
    const std::uint32_t field = ttk::Theme::palette().field.value;

    canvas.full();

    EXPECT_EQ(canvas.at(x, y), field);

    edit->set_text(numbered_lines(40));
    canvas.frame();

    EXPECT_NE(canvas.at(x, y), field) << "no thumb at the top of the lane";
}

TEST_F(TextEditTest, ThumbMovesToTheBottomWithTheScroll) {
    ttk::TextEdit *edit = make(numbered_lines(120));
    const int x = static_cast<int>(edit->box().x + edit->box().w - ttk::Theme::lane + 5.0);
    const int top = static_cast<int>(edit->box().y + PAD_Y + 6.0);
    const int bottom = static_cast<int>(edit->box().y + PAD_Y + view_height() - 6.0);
    const std::uint32_t field = ttk::Theme::palette().field.value;

    canvas.full();

    EXPECT_NE(canvas.at(x, top), field);
    EXPECT_EQ(canvas.at(x, bottom), field);

    edit->wheel(-1000.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    canvas.frame();

    EXPECT_EQ(canvas.at(x, top), field);
    EXPECT_NE(canvas.at(x, bottom), field);
}

TEST_F(TextEditTest, EditingRepaintsMatchAFullOne) {
    edit_and_compare(canvas, make(ragged_lines(40)), "plain");
    edit_and_compare(canvas, make(ragged_lines(40))->numbered(), "numbered");
    edit_and_compare(canvas, make(ragged_lines(40))->wrapped(), "wrapped");
    edit_and_compare(canvas, make(ragged_lines(40))->numbered()->wrapped(), "numbered and wrapped");
    edit_and_compare(canvas, make(ragged_lines(97))->numbered(), "numbered past a hundred lines");
}

TEST_F(TextEditTest, LeavingAWrappedRowRepaintsTheNumberOfItsLine) {
    ttk::TextEdit *edit = make("short\n" + std::string(140, 'w') + "\nshort");

    edit->numbered()->wrapped();
    canvas.root().focus(edit);
    canvas.frame();
    edit->key(controls::key(Code::Down));
    edit->key(controls::key(Code::End));
    canvas.frame();
    edit->key(controls::key(Code::Down));
    canvas.frame();

    EXPECT_TRUE(canvas.matches_full()) << "the number of the line left kept its current shade";
}

TEST_F(TextEditTest, GoingToALineOutOfViewRepaintsTheView) {
    ttk::TextEdit *edit = focused(numbered_lines(80));

    edit->numbered();
    canvas.frame();
    edit->go_to(50);
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the view scrolled without being repainted";
}

TEST_F(TextEditTest, SelectingElsewhereDropsTheOldSelection) {
    ttk::TextEdit *edit = focused(numbered_lines(8));

    edit->numbered();
    canvas.frame();
    edit->select(0, 3);
    canvas.frame();
    edit->select(20, 23);
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the first selection was left highlighted";

    edit->go_to(6);
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the gutter kept the old current line";
}

TEST_F(TextEditTest, ShiftDoubleClickDropsTheExtendedSelection) {
    const ttk::TextEdit *edit = focused(numbered_lines(8));

    canvas.root().set_now(10.0);
    press_cell(edit, 0, 1);
    canvas.frame();
    canvas.root().set_now(20.0);
    press_cell(edit, 5, 1, 0.0, true);
    canvas.frame();
    canvas.root().set_now(20.1);
    press_cell(edit, 5, 1, 0.0, true);
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "rows the word selection left kept their highlight";
}

TEST_F(TextEditTest, JoiningLinesAtTheSameRowCountRenumbersTheLinesBelow) {
    ttk::TextEdit *edit = make("", fitting(40.0));

    edit->set_text(std::string(30, 'a') + "\n" + std::string(30, 'b') + "\nccc\nddd\neee");
    edit->numbered()->wrapped();
    canvas.root().focus(edit);
    canvas.frame();
    edit->key(controls::key(Code::End));
    canvas.frame();
    edit->key(controls::key(Code::Delete));
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the lines below kept their old numbers";
}

TEST_F(TextEditTest, SplittingAWrappedLineAtItsBreakRenumbersTheLinesBelow) {
    ttk::TextEdit *edit = make("", fitting(40.0));

    edit->set_text(std::string(30, 'a') + std::string(30, 'b') + "\nccc\nddd\neee");
    edit->numbered()->wrapped();
    canvas.root().focus(edit);
    canvas.frame();

    for (int at = 0; at < 30; ++at) {
        edit->key(controls::key(Code::Right));
    }

    canvas.frame();
    edit->key(controls::key(Code::Return));
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the lines below kept their old numbers";
}

TEST_F(TextEditTest, EmptyingAndRefillingRepaintsMatchAFullOne) {
    ttk::TextEdit *edit = make("ab");

    edit->placeholder("Nothing here");
    canvas.root().focus(edit);
    canvas.frame();

    for (int at = 0; at < 2; ++at) {
        edit->key(controls::key(Code::Backspace));
        canvas.frame();

        EXPECT_TRUE(canvas.matches_full()) << "backspace " << at;
    }

    edit->wrote("c");
    canvas.frame();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(TextEditTest, ScrollingRepaintsMatchAFullOne) {
    ttk::TextEdit *edit = focused(numbered_lines(60));

    edit->numbered();
    canvas.frame();
    edit->wheel(-2.0, ttk::Pointer{.x = 100.0, .y = 100.0});
    canvas.frame();
    edit->key(key(Code::PageDown, false, true));
    canvas.frame();
    edit->wrote("typed\n");
    canvas.frame();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(TextEditTest, CogIsHiddenByDefault) {
    const ttk::TextEdit edit;

    EXPECT_TRUE(edit.children().empty());
}

TEST_F(TextEditTest, CogOpensAndClosesTheSettingsMenu) {
    const ttk::TextEdit *edit = make("abc", BOX, ttk::TextEdit::Cog::Shown);

    ASSERT_EQ(edit->children().size(), 1U);

    const BLRect cog = edit->children().front()->box();

    ASSERT_GT(cog.w, 0.0);

    controls::click(canvas.root(), cog.x + (cog.w / 2.0), cog.y + (cog.h / 2.0));

    EXPECT_TRUE(canvas.root().has_dismiss());
    EXPECT_EQ(canvas.root().layer(ttk::Root::POPUPS)->children().size(), 1U);

    controls::click(canvas.root(), cog.x + (cog.w / 2.0), cog.y + (cog.h / 2.0));

    EXPECT_FALSE(canvas.root().has_dismiss());
    EXPECT_TRUE(canvas.root().layer(ttk::Root::POPUPS)->children().empty());
}

TEST_F(TextEditTest, CogSitsInTheTopRightCorner) {
    const ttk::TextEdit *edit = make("abc", BOX, ttk::TextEdit::Cog::Shown);
    const BLRect cog = edit->children().front()->box();

    EXPECT_DOUBLE_EQ(cog.y, BOX.y + 2.0);
    EXPECT_DOUBLE_EQ(cog.x + cog.w, BOX.x + BOX.w - ttk::Theme::lane - 2.0);
}

TEST_F(TextEditTest, DestroyingTheEditorClosesItsMenu) {
    const ttk::TextEdit *edit = make("abc", BOX, ttk::TextEdit::Cog::Shown);
    const BLRect cog = edit->children().front()->box();

    controls::click(canvas.root(), cog.x + (cog.w / 2.0), cog.y + (cog.h / 2.0));
    ASSERT_TRUE(canvas.root().has_dismiss());

    ttk::Widget *holder = edit->parent();

    holder->erase(edit);

    EXPECT_FALSE(canvas.root().has_dismiss());
    EXPECT_TRUE(canvas.root().layer(ttk::Root::POPUPS)->children().empty());
}

TEST_F(TextEditTest, LongLineTypingAtTheEnd) {
    ttk::TextEdit *edit = focused(std::string(5000, 'x'));

    edit->key(key(Code::End));
    edit->wrote("!");
    edit->key(key(Code::Home));
    edit->key(key(Code::Delete));

    EXPECT_EQ(edit->text().size(), 5000U);
    EXPECT_EQ(edit->text().back(), '!');
}

namespace decorated {
using Ink = ttk::TextEdit::Ink;

constexpr BLRgba32 RED{0xffff0000};
constexpr BLRgba32 GREEN{0xff00ff00};
constexpr BLRgba32 BLUE{0xff0000ff};

class Decorator final : public ttk::TextEdit::Decorator {
public:
    std::vector<std::size_t> changes;
    std::vector<std::size_t> asked;
    std::vector<Ink> runs;
    std::size_t inkedLine = 0;

    std::size_t washed = SIZE_MAX;
    std::size_t markFrom = SIZE_MAX;
    std::size_t markTo = 0;
    std::size_t replaced = SIZE_MAX;
    BLRect drawnRow{};

    void changed(const std::size_t line) override { changes.push_back(line); }

    void inks(const std::size_t line, std::string_view /*text*/, std::vector<Ink> &out) override {
        asked.push_back(line);

        if (line == inkedLine) {
            out.insert(out.end(), runs.begin(), runs.end());
        }
    }

    BLRgba32 wash(const std::size_t line) override { return line == washed ? GREEN : BLRgba32{}; }

    BLRgba32 mark(const std::size_t line) override { return line >= markFrom && line <= markTo ? RED : BLRgba32{}; }

    bool draw(const std::size_t line, const ttk::Painter &painter, const BLRect &row) override {
        if (line != replaced) {
            return false;
        }

        drawnRow = row;
        painter.fill(BLRect{row.x, row.y + 2.0, 20.0, row.h - 4.0}, BLUE);

        return true;
    }
};

// Clearly red, which neither the field nor the text colour of either palette is.
bool reddish(const std::uint32_t pixel) {
    const int red = controls::channel(pixel, 16);
    const int green = controls::channel(pixel, 8);
    const int blue = controls::channel(pixel, 0);

    return red - green > 60 && red - blue > 60;
}

class DecoratedTest : public TextEditTest {
protected:
    Decorator decorator;

    // The cells of `row` from column `from` up to column `to`, inset from the row's top and bottom.
    [[nodiscard]] BLRectI cells(const ttk::TextEdit *edit, const int row, const double from, const double to) const {
        const double x = edit->box().x + PAD_X;

        return BLRectI{static_cast<int>(std::ceil(x + (from * cw))),
                       static_cast<int>(edit->box().y + PAD_Y + (row * lh) + 2.0),
                       static_cast<int>(std::floor((to - from) * cw)) - 1,
                       static_cast<int>(lh - 4.0)};
    }

    [[nodiscard]] int red_in(const BLRectI &area) const {
        int found = 0;

        for (int y = area.y; y < area.y + area.h; ++y) {
            for (int x = area.x; x < area.x + area.w; ++x) {
                found += reddish(canvas.at(x, y)) ? 1 : 0;
            }
        }

        return found;
    }
};

TEST_F(DecoratedTest, EditingRepaintsMatchAFullOne) {
    ttk::TextEdit *edit = make(ragged_lines(40));

    decorator.runs = {Ink{.from = 0, .to = 4, .tone = RED}};
    decorator.inkedLine = 2;
    decorator.washed = 4;
    decorator.markFrom = 3;
    decorator.markTo = 5;
    edit->numbered()->decorate(&decorator);
    canvas.full();

    edit_and_compare(canvas, edit, "decorated");
    edit->decorate(nullptr);
}

TEST_F(DecoratedTest, InksColourTheirColumnsPastATab) {
    ttk::TextEdit *edit = make("ab\tcd ef");

    decorator.runs = {Ink{.from = 3, .to = 5, .tone = RED}};
    edit->decorate(&decorator);
    canvas.full();

    EXPECT_EQ(red_in(cells(edit, 0, 0, 4)), 0) << "text before the tab stop was inked";
    EXPECT_GT(red_in(cells(edit, 0, 4, 6)), 0) << "the run after the tab was not inked";
    EXPECT_EQ(red_in(cells(edit, 0, 6.2, 9)), 0) << "the ink ran past its end";
}

TEST_F(DecoratedTest, InksFollowTheTextOntoWrappedRows) {
    ttk::TextEdit *edit = make("aaaa bbbb cccc", fitting(10));

    edit->wrapped();
    decorator.runs = {Ink{.from = 5, .to = 14, .tone = RED}};
    edit->decorate(&decorator);
    canvas.full();

    EXPECT_EQ(red_in(cells(edit, 0, 0, 4)), 0);
    EXPECT_GT(red_in(cells(edit, 0, 5, 9)), 0) << "the part on the first row was not inked";
    EXPECT_GT(red_in(cells(edit, 1, 0, 4)), 0) << "the part on the wrapped row was not inked";
}

TEST_F(DecoratedTest, InksInTheTextColourPaintAsNoInksDo) {
    ttk::TextEdit *edit = make("select\tname, 'x' from t\n  where a > 1");
    const BLRectI area{static_cast<int>(BOX.x), static_cast<int>(BOX.y), static_cast<int>(BOX.w), 60};

    canvas.full();

    const std::vector<std::uint32_t> plain = controls::pixels_in(canvas, area);
    const BLRgba32 text = ttk::Theme::palette().text;

    decorator.runs = {
            Ink{.from = 0, .to = 6, .tone = text},
            Ink{.from = 7, .to = 11, .tone = text},
            Ink{.from = 13, .to = 16, .tone = text},
    };
    edit->decorate(&decorator);
    canvas.full();

    EXPECT_EQ(plain, controls::pixels_in(canvas, area));
}

TEST_F(DecoratedTest, InksAreAskedOnlyForLinesShownAndOncePerLine) {
    ttk::TextEdit *edit = make(numbered_lines(200));

    edit->decorate(&decorator);
    canvas.full();

    const auto shown = static_cast<std::size_t>(std::ceil(view_height() / lh)) + 1;

    ASSERT_FALSE(decorator.asked.empty());
    EXPECT_LE(decorator.asked.size(), shown);
    EXPECT_LE(*std::ranges::max_element(decorator.asked), shown);
}

TEST_F(DecoratedTest, InksAreAskedOncePerWrappedLine) {
    ttk::TextEdit *edit = make("aaaa bbbb cccc dddd eeee", fitting(10));

    edit->wrapped();
    edit->decorate(&decorator);
    canvas.full();
    decorator.asked.clear();
    canvas.full();

    EXPECT_EQ(decorator.asked, (std::vector<std::size_t>{0})) << "a wrapped line was asked for each of its rows";
}

TEST_F(DecoratedTest, WashFillsBehindEveryRowOfItsLine) {
    ttk::TextEdit *edit = make("aaaa bbbb cccc\nnext", fitting(10));
    const int x = static_cast<int>(edit->box().x + edit->box().w - 4.0);
    const auto rowY = [&](const int row) { return static_cast<int>(edit->box().y + PAD_Y + (row * lh) + 2.0); };

    edit->wrapped();
    decorator.washed = 0;
    edit->decorate(&decorator);
    canvas.full();

    EXPECT_EQ(canvas.at(x, rowY(0)), GREEN.value);
    EXPECT_EQ(canvas.at(x, rowY(1)), GREEN.value) << "the wrapped row of the line was not washed";
    EXPECT_EQ(canvas.at(x, rowY(2)), ttk::Theme::palette().field.value);
}

TEST_F(DecoratedTest, MarksJoinIntoOneBarBesideTheNumbers) {
    ttk::TextEdit *edit = make("one\ntwo\nthree\nfour");

    edit->numbered();
    decorator.markFrom = 1;
    decorator.markTo = 2;
    edit->decorate(&decorator);
    canvas.full();

    const int x = static_cast<int>(edit->box().x + gutter(4) - 5.0);
    const auto rowY = [&](const double row) { return static_cast<int>(edit->box().y + PAD_Y + (row * lh)); };

    EXPECT_NE(canvas.at(x, rowY(0.5)), RED.value);
    EXPECT_EQ(canvas.at(x, rowY(1.5)), RED.value);
    EXPECT_EQ(canvas.at(x, rowY(2.0)), RED.value) << "the bar breaks between marked lines";
    EXPECT_EQ(canvas.at(x, rowY(2.5)), RED.value);
    EXPECT_NE(canvas.at(x, rowY(3.5)), RED.value);
}

TEST_F(DecoratedTest, MarksSitAtTheLeftEdgeWithoutNumbers) {
    ttk::TextEdit *edit = make("one\ntwo");

    decorator.markFrom = 1;
    decorator.markTo = 1;
    edit->decorate(&decorator);
    canvas.full();

    const int x = static_cast<int>(edit->box().x + 4.0);

    EXPECT_EQ(canvas.at(x, static_cast<int>(edit->box().y + PAD_Y + (1.5 * lh))), RED.value);
    EXPECT_NE(canvas.at(x, static_cast<int>(edit->box().y + PAD_Y + (0.5 * lh))), RED.value);
}

TEST_F(DecoratedTest, DrawReplacesTheTextOfItsLine) {
    ttk::TextEdit *edit = make("abc\nGO\nxyz");
    const BLRgba32 text = ttk::Theme::palette().text;
    const auto inked = [&](const int row) { return controls::count_near(canvas, cells(edit, row, 0, 3), text, 60); };

    canvas.full();

    ASSERT_GT(inked(1), 0);

    decorator.replaced = 1;
    edit->decorate(&decorator);
    canvas.full();

    EXPECT_EQ(inked(1), 0) << "the replaced line's text was drawn too";
    EXPECT_GT(inked(0), 0);
    EXPECT_GT(inked(2), 0);
    EXPECT_GT(controls::count_near(canvas, cells(edit, 1, 0, 2), BLUE, 0), 0) << "the decorator's drawing is missing";
    EXPECT_DOUBLE_EQ(decorator.drawnRow.x, edit->box().x + PAD_X);
    EXPECT_DOUBLE_EQ(decorator.drawnRow.y, edit->box().y + PAD_Y + lh);
    EXPECT_DOUBLE_EQ(decorator.drawnRow.w, text_width());
    EXPECT_DOUBLE_EQ(decorator.drawnRow.h, lh);
}

TEST_F(DecoratedTest, ChangedNamesTheFirstLineTouched) {
    ttk::TextEdit *edit = focused("one\ntwo\nthree");

    edit->decorate(&decorator);
    edit->set_text("one\ntwo\nthree");
    edit->go_to(2);
    edit->wrote("x");
    edit->key(key(Code::Left));
    edit->key(key(Code::Backspace));
    edit->key(key('z', true));

    EXPECT_EQ(decorator.changes, (std::vector<std::size_t>{0, 0, 2, 1, 1}));
}

class Telling final : public ttk::TextEdit::Decorator {
public:
    const Calls *calls = nullptr;
    std::vector<std::size_t> editedBefore;

    void changed(std::size_t /*line*/) override { editedBefore.push_back(calls->texts.size()); }
};

TEST_F(DecoratedTest, ChangedComesBeforeEdited) {
    ttk::TextEdit *edit = focused("one");
    Telling telling;

    telling.calls = &calls;
    edit->decorate(&telling);
    edit->insert("x");

    EXPECT_EQ(telling.editedBefore, (std::vector<std::size_t>{0, 0}));
    EXPECT_EQ(calls.texts.size(), 1U);
}

TEST_F(DecoratedTest, DetachingDrawsPlainTextAgain) {
    ttk::TextEdit *edit = make("abcdef");

    decorator.runs = {Ink{.from = 0, .to = 6, .tone = RED}};
    edit->decorate(&decorator);
    canvas.full();

    ASSERT_GT(red_in(cells(edit, 0, 0, 6)), 0);

    edit->decorate(nullptr);
    canvas.frame();

    EXPECT_EQ(red_in(cells(edit, 0, 0, 6)), 0);
}
}

TEST_F(TextEditTest, SelectedIsTheOrderedRange) {
    ttk::TextEdit *edit = make("hello world");

    edit->select(8, 2);

    EXPECT_EQ(edit->selected().from, 2U);
    EXPECT_EQ(edit->selected().to, 8U);
    EXPECT_EQ(edit->caret(), 2U);
    EXPECT_EQ(edit->selection(), "llo wo");
}

TEST_F(TextEditTest, SelectedIsEmptyAtTheCaret) {
    ttk::TextEdit *edit = focused("hello");

    edit->key(key(Code::Right));
    edit->key(key(Code::Right));

    EXPECT_EQ(edit->selected().from, 2U);
    EXPECT_EQ(edit->selected().to, 2U);
    EXPECT_EQ(edit->caret(), 2U);
}

TEST_F(TextEditTest, SelectClampsAndKeepsToWholeCharacters) {
    ttk::TextEdit *edit = make("a\xc3\xa9z");

    edit->select(2, 99);

    EXPECT_EQ(edit->selected().from, 1U) << "the anchor was left inside a character";
    EXPECT_EQ(edit->selected().to, 4U);
}

TEST_F(TextEditTest, LinesAreLookedUpByOffset) {
    const ttk::TextEdit *edit = make("one\ntwo\n\nfour");

    EXPECT_EQ(edit->line_count(), 4U);
    EXPECT_EQ(edit->line_of(0), 0U);
    EXPECT_EQ(edit->line_of(3), 0U);
    EXPECT_EQ(edit->line_of(4), 1U);
    EXPECT_EQ(edit->line_of(8), 2U);
    EXPECT_EQ(edit->line_of(9), 3U);
    EXPECT_EQ(edit->line_of(500), 3U);
    EXPECT_EQ(edit->line_start(1), 4U);
    EXPECT_EQ(edit->line_end(1), 7U);
    EXPECT_EQ(edit->line_end(3), 13U);
    EXPECT_EQ(edit->line_start(9), 13U);
}

TEST_F(TextEditTest, OnSelectFiresOncePerChange) {
    ttk::TextEdit *edit = focused("one two\nthree");
    int told = 0;

    edit->on_select([&] { ++told; });

    edit->key(key(Code::Right));
    EXPECT_EQ(told, 1);

    edit->key(key(Code::Home));
    edit->key(key(Code::Left));
    EXPECT_EQ(told, 2) << "a key that left the caret where it was still told";

    canvas.frame();
    canvas.frame();
    EXPECT_EQ(told, 2) << "a frame told";

    edit->key(key(Code::Right, false, true));
    EXPECT_EQ(told, 3);

    edit->select_all();
    EXPECT_EQ(told, 4);

    edit->key(key(Code::Right));
    EXPECT_EQ(told, 5);

    edit->wrote("x");
    EXPECT_EQ(told, 6);

    edit->select(2, 4);
    EXPECT_EQ(told, 7);

    press_cell(edit, 1, 2);
    EXPECT_EQ(told, 8);

    edit->set_text("fresh");
    EXPECT_EQ(told, 9);
}

TEST_F(TextEditTest, OnSelectSeesTheNewCaret) {
    ttk::TextEdit *edit = focused("abc");
    std::size_t seen = 0;

    edit->on_select([&] { seen = edit->caret(); });
    edit->key(key(Code::End));

    EXPECT_EQ(seen, 3U);
}

TEST_F(TextEditTest, SpotIsTheCellACharacterTakesOnScreen) {
    const ttk::TextEdit *edit = focused("one\ntwo");
    const BLRect at = edit->spot(5);

    EXPECT_NEAR(at.x, BOX.x + PAD_X + cw, 0.01);
    EXPECT_NEAR(at.y, BOX.y + PAD_Y + lh, 0.01);
    EXPECT_NEAR(at.w, cw, 0.01);
    EXPECT_NEAR(at.h, lh, 0.01);
    EXPECT_NEAR(edit->text_box().x, BOX.x + 1.0, 0.01);
}

TEST_F(TextEditTest, SpotMovesWithTheScroll) {
    ttk::TextEdit *edit = focused(numbered_lines(200));

    edit->go_to(150);
    canvas.frame();

    const BLRect view = edit->text_box();
    const BLRect far = edit->spot(edit->line_start(150));

    EXPECT_GE(far.y, view.y);
    EXPECT_LE(far.y + far.h, view.y + view.h);
    EXPECT_LT(edit->spot(0).y, view.y) << "the first line was not scrolled out of view";
}

TEST_F(TextEditTest, OnScrollIsToldOfAScrollAndNothingElse) {
    ttk::TextEdit *edit = focused(numbered_lines(200));
    int told = 0;

    edit->on_scroll([&] { ++told; });

    edit->select(2, 4);
    EXPECT_EQ(told, 0) << "a selection in view told";

    edit->wheel(-2.0, ttk::Pointer{.x = BOX.x + 40.0, .y = BOX.y + 40.0});
    EXPECT_EQ(told, 1);

    edit->wheel(-2.0, ttk::Pointer{.x = BOX.x + 40.0, .y = BOX.y + 40.0});
    edit->go_to(0);
    EXPECT_EQ(told, 3);

    edit->wheel(2.0, ttk::Pointer{.x = BOX.x + 40.0, .y = BOX.y + 40.0});
    EXPECT_EQ(told, 3) << "a wheel against the top told";

    edit->go_to(150);
    edit->set_text("fresh");
    EXPECT_EQ(told, 5) << "set_text going back to the top did not tell";
}

TEST_F(TextEditTest, GoToCentresAFarLine) {
    ttk::TextEdit *edit = focused(numbered_lines(200));
    const double rows = view_height() / lh;

    edit->go_to(150);
    canvas.frame();

    EXPECT_EQ(edit->caret(), edit->line_start(150));

    press_cell(edit, std::floor(rows / 2.0), 0);

    EXPECT_NEAR(static_cast<double>(edit->line_of(edit->caret())), 150.0, 1.0);
}

TEST_F(TextEditTest, GoToANearLineDoesNotScroll) {
    ttk::TextEdit *edit = focused(numbered_lines(200));

    edit->go_to(3);
    canvas.frame();
    press_cell(edit, 0, 0);

    EXPECT_EQ(edit->caret(), 0U);
}

TEST_F(TextEditTest, GoToBeforeTheFirstLayoutScrollsAtIt) {
    auto made = std::make_unique<ttk::TextEdit>();

    made->set_text(numbered_lines(200));
    made->go_to(120);

    const ttk::TextEdit *edit = controls::mount(canvas, std::move(made), BOX);
    const double rows = view_height() / lh;

    press_cell(edit, std::floor(rows / 2.0), 0);

    EXPECT_NEAR(static_cast<double>(edit->line_of(edit->caret())), 120.0, 1.0);
}

TEST_F(TextEditTest, SelectScrollsTheCaretIntoView) {
    ttk::TextEdit *edit = focused(numbered_lines(200));

    edit->select(edit->line_start(100), edit->line_end(100));
    canvas.frame();

    EXPECT_EQ(edit->selection(), "L100");

    press_cell(edit, std::floor(view_height() / lh / 2.0), 0);

    EXPECT_NEAR(static_cast<double>(edit->line_of(edit->caret())), 100.0, 1.0);
}

TEST_F(TextEditTest, InsertReplacesTheSelectionAndReportsIt) {
    ttk::TextEdit *edit = focused("SELECT * FROM t");

    edit->select(7, 8);
    edit->insert("a,\r\nb");

    EXPECT_EQ(edit->text(), "SELECT a,\nb FROM t");
    EXPECT_EQ(edit->caret(), 11U);
    EXPECT_EQ(calls.texts, (std::vector<std::string>{"SELECT a,\nb FROM t"}));
}

TEST_F(TextEditTest, InsertUndoesAsOneStepApartFromTyping) {
    ttk::TextEdit *edit = focused();

    edit->wrote("a");
    edit->wrote("b");
    edit->insert("{name}");
    edit->wrote("c");

    EXPECT_EQ(edit->text(), "ab{name}c");

    edit->key(key('z', true));
    EXPECT_EQ(edit->text(), "ab{name}");

    edit->key(key('z', true));
    EXPECT_EQ(edit->text(), "ab");

    edit->key(key('z', true));
    EXPECT_EQ(edit->text(), "");
}

TEST_F(TextEditTest, InsertIsIgnoredWhileReadOnly) {
    ttk::TextEdit *edit = make("keep");

    edit->read_only();
    edit->insert("x");

    EXPECT_EQ(edit->text(), "keep");
    EXPECT_TRUE(calls.texts.empty());
}

// Colours, washes and marks every third line, and marks what is selected, as a script pane does.
class Stripes final : public ttk::TextEdit::Decorator {
public:
    explicit Stripes(const ttk::TextEdit *edit) : _edit(edit) {}

    void inks(const std::size_t line, const std::string_view text, std::vector<ttk::TextEdit::Ink> &out) override {
        if (line % 3 == 0 && text.size() > 2) {
            out.push_back({.from = 1, .to = text.size() - 1, .tone = ttk::Theme::palette().danger});
        }
    }

    [[nodiscard]] BLRgba32 wash(const std::size_t line) override {
        return line % 3 == 1 ? ttk::Theme::palette().dangerSoft : BLRgba32{};
    }

    [[nodiscard]] BLRgba32 mark(const std::size_t line) override {
        const ttk::TextEdit::Range range = _edit->selected();

        return range.from != range.to && line >= _edit->line_of(range.from) && line <= _edit->line_of(range.to - 1)
                       ? ttk::Theme::palette().accent
                       : BLRgba32{};
    }

private:
    const ttk::TextEdit *_edit;
};

struct Shape {
    const char *name;
    bool numbered;
    bool wrapped;
    bool bare;
    bool cog;
    bool decorated;
};

// Every way of moving, scrolling, selecting and editing, in random order and several to a frame.
void act_and_compare(const Shape &shape, const double scale) {
    tests::Canvas window;

    window.set_scale(scale);

    ttk::TextEdit *edit = controls::mount(
            window,
            std::make_unique<ttk::TextEdit>(std::function<void(const std::string &)>{},
                                            shape.cog ? ttk::TextEdit::Cog::Shown : ttk::TextEdit::Cog::Hidden),
            BLRect{20, 20.25, 360, 197.6});
    Stripes stripes(edit);

    edit->numbered(shape.numbered)->wrapped(shape.wrapped)->bare(shape.bare);
    edit->set_text(ragged_lines(60));

    if (shape.decorated) {
        edit->decorate(&stripes);
    }

    ttk::Root &root = window.root();

    root.focus(edit);
    window.frame();

    std::mt19937 dice(11);
    const auto roll = [&dice](const int below) { return static_cast<int>(dice() % static_cast<unsigned>(below)); };
    const std::vector<int> moves = {
            Code::Left, Code::Right, Code::Up, Code::Down, Code::PageUp, Code::PageDown, Code::Home, Code::End};

    for (int step = 0; step < 120; ++step) {
        for (int op = 1 + roll(3); op > 0; --op) {
            switch (roll(9)) {
                case 0:
                    root.wheel(roll(2) == 0 ? -1.0 : 1.0, 150, 100);
                    break;
                case 1:
                    root.wheel(0.0, roll(2) == 0 ? -1.0 : 1.0, ttk::Pointer{.x = 150, .y = 100});
                    break;
                case 2:
                    controls::sweep(root, 375, 40 + roll(140), 375, 40 + roll(140));
                    break;
                case 3:
                    controls::sweep(root, 70 + roll(250), 60 + roll(140), 70 + roll(250), 60 + roll(140));
                    break;
                case 4:
                    edit->key(key(Code::Return));
                    break;
                case 5:
                    edit->key(key(roll(2) == 0 ? Code::Backspace : Code::Delete));
                    break;
                case 6:
                    edit->wrote(roll(3) == 0 ? "one\ntwo\nthree" : "g|");
                    break;
                case 7:
                    edit->key(key('z', true, roll(2) == 0));
                    break;
                default:
                    edit->key(key(moves[static_cast<std::size_t>(roll(8))], roll(4) == 0, roll(2) == 0));
                    break;
            }
        }

        window.frame();

        ASSERT_TRUE(window.nearly_matches_full()) << shape.name << ", step " << step << " at scale " << scale;
    }

    edit->decorate(nullptr);
}

class TextEditShapes : public controls::Painted, public ::testing::WithParamInterface<Shape> {
protected:
    void TearDown() override {
        tests::Canvas window;

        window.set_scale(1.0);
        window.frame();
    }
};

TEST_P(TextEditShapes, EveryActionMatchesAFullRepaint) {
    act_and_compare(GetParam(), 1.0);
}

TEST_P(TextEditShapes, EveryActionMatchesAFullRepaintAtOneAndAQuarter) {
    act_and_compare(GetParam(), 1.25);
}

TEST_P(TextEditShapes, EveryActionMatchesAFullRepaintAtOneAndAHalf) {
    act_and_compare(GetParam(), 1.5);
}

INSTANTIATE_TEST_SUITE_P(Modes,
                         TextEditShapes,
                         ::testing::Values(Shape{"plain", false, false, false, false, false},
                                           Shape{"numbered", true, false, false, false, false},
                                           Shape{"wrapped", false, true, false, false, false},
                                           Shape{"numbered and wrapped", true, true, false, true, false},
                                           Shape{"bare and decorated", true, false, true, false, true},
                                           Shape{"wrapped and decorated", true, true, true, false, true}),
                         [](const auto &made) {
                             std::string name = made.param.name;

                             std::ranges::replace(name, ' ', '_');

                             return name;
                         });

TEST_F(TextEditTest, AWheelNotchMovesThePixels) {
    ttk::TextEdit *edit = focused(numbered_lines(80));

    edit->numbered();
    canvas.frame();
    canvas.root().wheel(-1.0, 100, 100);

    EXPECT_LT(canvas.frame(), static_cast<std::size_t>(360 * 120)) << "the whole view was repainted";
    EXPECT_TRUE(canvas.nearly_matches_full());
}

TEST_F(TextEditTest, ABrokenLineMovesTheRowsBelow) {
    ttk::TextEdit *edit = focused(numbered_lines(80));

    edit->numbered();
    canvas.frame();
    edit->key(key(Code::Return));

    EXPECT_LT(canvas.frame(), static_cast<std::size_t>(360 * 120)) << "the rows below were repainted";
    EXPECT_TRUE(canvas.nearly_matches_full());
}

// A bar over the text, as an application lays one over an editor beside it in the tree.
TEST_F(TextEditTest, AWidgetOverTheTextStaysPutInAScroll) {
    auto frame = std::make_unique<ttk::Widget>();
    ttk::TextEdit *edit = frame->append(std::make_unique<ttk::TextEdit>());
    auto holder = std::make_unique<controls::Holder>();

    holder->spot = BLRect{120, 80, 60, 24};

    auto over = std::make_unique<ttk::TextEdit>();

    over->set_text("bar");
    holder->append(std::move(over));
    frame->append(std::move(holder));
    controls::mount(canvas, std::move(frame), BOX);
    edit->set_text(numbered_lines(80));
    canvas.frame();
    edit->wheel(-1.0, ttk::Pointer{.x = 40, .y = 40});
    canvas.frame();

    EXPECT_TRUE(canvas.nearly_matches_full()) << "the widget over the text was moved with it";
}
}
