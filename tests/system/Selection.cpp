// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <vector>

#include <gtest/gtest.h>

#include "ttk/util/Selection.h"

namespace {
using Rows = std::vector<int>;

class SelectionTest : public ::testing::Test {
protected:
    ttk::Selection selection;

    void SetUp() override { selection.reset(10); }

    [[nodiscard]] Rows selected() const {
        Rows rows;

        selection.each([&rows](const int row) { rows.push_back(row); });

        return rows;
    }

    void click(const int row, const bool ctrl = false, const bool shift = false) { selection.click(row, ctrl, shift); }
};

TEST_F(SelectionTest, StartsEmpty) {
    EXPECT_EQ(selection.size(), 10U);
    EXPECT_EQ(selection.count(), 0U);
    EXPECT_EQ(selection.anchor(), -1);
    EXPECT_EQ(selection.current(), -1);
    EXPECT_TRUE(selected().empty());
}

TEST_F(SelectionTest, PlainClickSelectsTheRowAlone) {
    click(2);
    click(5, true);
    click(7);

    EXPECT_EQ(selected(), (Rows{7}));
    EXPECT_EQ(selection.anchor(), 7);
    EXPECT_EQ(selection.current(), 7);
}

TEST_F(SelectionTest, PlainClickOnTheLoneRowChangesNothing) {
    EXPECT_TRUE(selection.click(3, false, false));
    EXPECT_FALSE(selection.click(3, false, false));
}

TEST_F(SelectionTest, CtrlTogglesTheRowAndMovesTheAnchor) {
    click(2);
    click(5, true);

    EXPECT_EQ(selected(), (Rows{2, 5}));
    EXPECT_EQ(selection.anchor(), 5);

    EXPECT_TRUE(selection.click(2, true, false));

    EXPECT_EQ(selected(), (Rows{5}));
    EXPECT_EQ(selection.anchor(), 2) << "a Ctrl click that unselects still moves the anchor";
    EXPECT_EQ(selection.current(), 2);
}

TEST_F(SelectionTest, ShiftRunsFromTheAnchorOverACtrlBase) {
    click(1);
    click(8, true);
    click(4, true);
    click(6, false, true);

    EXPECT_EQ(selected(), (Rows{1, 4, 5, 6, 8}));
    EXPECT_EQ(selection.count(), 5U);
    EXPECT_EQ(selection.anchor(), 4);
    EXPECT_EQ(selection.current(), 6);

    click(2, false, true);

    EXPECT_EQ(selected(), (Rows{1, 2, 3, 4, 8})) << "the run did not move with the second Shift click";
    EXPECT_EQ(selection.count(), 5U);
}

TEST_F(SelectionTest, ShiftOnTheSameRowAgainChangesNothing) {
    click(2);

    EXPECT_TRUE(selection.click(5, false, true));
    EXPECT_FALSE(selection.click(5, false, true));
}

TEST_F(SelectionTest, CtrlShiftCommitsTheRunIntoTheBase) {
    click(0);
    click(3, true, true);

    EXPECT_EQ(selected(), (Rows{0, 1, 2, 3}));

    click(7, true);
    click(9, true, true);

    EXPECT_EQ(selected(), (Rows{0, 1, 2, 3, 7, 8, 9}));

    click(8, false, true);

    EXPECT_EQ(selected(), (Rows{0, 1, 2, 3, 7, 8, 9})) << "a committed run shrank with a later Shift click";
    EXPECT_EQ(selection.count(), 7U);
}

TEST_F(SelectionTest, ShiftWithoutAnAnchorSelectsTheRowAlone) {
    click(4, false, true);

    EXPECT_EQ(selected(), (Rows{4}));
    EXPECT_EQ(selection.anchor(), 4);

    selection.reset(10);
    click(6, true, true);

    EXPECT_EQ(selected(), (Rows{6}));
    EXPECT_EQ(selection.anchor(), 6);
}

TEST_F(SelectionTest, SelectAllSelectsEveryRowAndKeepsTheAnchor) {
    click(3);

    EXPECT_TRUE(selection.select_all());
    EXPECT_EQ(selection.count(), 10U);
    EXPECT_EQ(selection.anchor(), 3);
    EXPECT_FALSE(selection.select_all());

    click(5, true);

    EXPECT_EQ(selection.count(), 9U);
    EXPECT_FALSE(selection.selected(5));
}

TEST_F(SelectionTest, ClearKeepsTheCurrentRow) {
    click(2);
    click(6, false, true);

    EXPECT_TRUE(selection.clear());
    EXPECT_EQ(selection.count(), 0U);
    EXPECT_TRUE(selected().empty());
    EXPECT_EQ(selection.current(), 6);
    EXPECT_FALSE(selection.clear());
}

TEST_F(SelectionTest, CountFollowsTheRunBothWays) {
    click(1, true);
    click(3, true);
    click(9, true);
    click(5, true);

    const auto expect = [this](const int to, const size_t count) {
        click(to, false, true);

        EXPECT_EQ(selection.count(), count) << "Shift to " << to;
        EXPECT_EQ(selected().size(), count) << "Shift to " << to;
    };

    expect(6, 5U);
    expect(9, 7U);
    expect(7, 6U);
    expect(3, 5U);
    expect(0, 7U);
    expect(2, 6U);
    expect(8, 7U);
    expect(5, 4U);
}

TEST_F(SelectionTest, SetRestoresRowsWithoutAnAnchor) {
    selection.set(2, true);
    selection.set(7, true);

    EXPECT_EQ(selected(), (Rows{2, 7}));
    EXPECT_EQ(selection.anchor(), -1);

    click(4, false, true);

    EXPECT_EQ(selected(), (Rows{4})) << "Shift without an anchor kept the restored rows";
}

TEST_F(SelectionTest, SetTakesARowOutOfTheRun) {
    click(2);
    click(6, false, true);
    selection.set(4, false);

    EXPECT_EQ(selected(), (Rows{2, 3, 5, 6}));
    EXPECT_EQ(selection.count(), 4U);
}
}
