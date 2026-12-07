// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cmath>

#include <gtest/gtest.h>

#include "ttk/draw/Pixels.h"

namespace {
class Grid : public ::testing::Test {
protected:
    BLImage image{64, 64, BL_FORMAT_PRGB32};
    BLContext context{image};

    void TearDown() override {
        ttk::Pixels::set_scale(1.0);
        context.end();
    }

    // `box` in window pixels, or nothing while the context is off the grid.
    BLRect pixels(const BLRect &box) {
        const ttk::Pixels::Window window(context);

        return window ? window.box(box) : BLRect{};
    }

    static bool whole(const double at) { return std::abs(at - std::round(at)) < 1e-9; }
};

TEST_F(Grid, AScaleOfOneLeavesTheContextAlone) {
    context.translate(0.5, 0.25);

    const ttk::Pixels::Window window(context);

    EXPECT_FALSE(window);
    EXPECT_EQ(context.final_transform().m20, 0.5);
}

TEST_F(Grid, EdgesLandOnWholeWindowPixels) {
    ttk::Pixels::set_scale(1.5);
    context.translate(3.0, 0.0);
    context.scale(1.5);

    for (const double at : {0.0, 1.0, 7.0, 33.0, 10.4}) {
        const BLRect box = pixels(BLRect{at, at, 21.0, 9.0});

        EXPECT_TRUE(whole(box.x) && whole(box.y) && whole(box.x + box.w) && whole(box.y + box.h)) << "at " << at;
    }
}

TEST_F(Grid, NeighboursMeetOnTheSamePixel) {
    ttk::Pixels::set_scale(1.5);
    context.scale(1.5);

    const BLRect left = pixels(BLRect{0.0, 0.0, 33.0, 10.0});
    const BLRect right = pixels(BLRect{33.0, 0.0, 20.0, 10.0});

    EXPECT_DOUBLE_EQ(left.x + left.w, right.x);
}

TEST_F(Grid, ThinLinesKeepOneWidthWhereverTheySit) {
    ttk::Pixels::set_scale(1.5);
    context.scale(1.5);

    for (const double at : {10.0, 11.0, 12.0, 13.0}) {
        EXPECT_DOUBLE_EQ(pixels(BLRect{0.0, at, 20.0, 1.0}).h, 1.0) << "at " << at;
        EXPECT_DOUBLE_EQ(pixels(BLRect{0.0, at, 20.0, 2.0}).h, 3.0) << "at " << at;
    }
}

TEST_F(Grid, ASideUnderAPixelIsLeftAlone) {
    ttk::Pixels::set_scale(1.5);
    context.scale(1.5);

    const BLRect box = pixels(BLRect{3.1, 2.0, 0.5, 4.0});

    EXPECT_DOUBLE_EQ(box.x, 3.1 * 1.5);
    EXPECT_DOUBLE_EQ(box.w, 0.75);
}

TEST_F(Grid, AContextOffTheDisplayScaleIsLeftAlone) {
    ttk::Pixels::set_scale(2.0);
    context.scale(1.9);

    const ttk::Pixels::Window window(context);

    EXPECT_FALSE(window);
    EXPECT_EQ(context.final_transform().m00, 1.9);
}

TEST_F(Grid, AWindowDrawsInWindowPixelsAndPutsTheTransformBack) {
    ttk::Pixels::set_scale(2.0);
    context.translate(4.0, 6.0);
    context.scale(2.0);

    {
        const ttk::Pixels::Window window(context);

        ASSERT_TRUE(window);
        EXPECT_EQ(context.final_transform().type(), BL_TRANSFORM_TYPE_IDENTITY);
        EXPECT_EQ(window.factor(), 2.0);

        const BLPoint at = window.point(BLPoint{1.5, 2.0});

        EXPECT_DOUBLE_EQ(at.x, 7.0);
        EXPECT_DOUBLE_EQ(at.y, 10.0);
        EXPECT_DOUBLE_EQ(window.line(1.0), 2.0);
    }

    EXPECT_EQ(context.final_transform().m00, 2.0);
    EXPECT_EQ(context.final_transform().m20, 4.0);
}

TEST_F(Grid, ALineKeepsTheWholePixelsItCovers) {
    ttk::Pixels::set_scale(1.5);
    context.scale(1.5);

    const ttk::Pixels::Window window(context);

    EXPECT_DOUBLE_EQ(window.line(1.0), 1.0);
    EXPECT_DOUBLE_EQ(window.line(2.0), 3.0);
    EXPECT_DOUBLE_EQ(window.line(0.5), 0.75);
}

// A row 9 below a view at 146 scrolled by 28 window pixels is 136.33333333333331, which maps to 204.49999999999997
// rather than 204.5.
TEST_F(Grid, AScrolledHalfPixelKeepsItsRounding) {
    ttk::Pixels::set_scale(1.5);
    context.scale(1.5);

    const double scrolled = (146.0 - (28.0 / 1.5)) + 9.0;
    const ttk::Pixels::Window window(context);

    EXPECT_EQ(window.point(BLPoint{0.0, scrolled}).y, 204.5);
    EXPECT_EQ(window.box(BLRect{0.0, scrolled, 10.0, 21.0}).y, 205.0);
}

TEST_F(Grid, NearestLandsOnAWholeWindowPixel) {
    ttk::Pixels::set_scale(1.5);

    EXPECT_DOUBLE_EQ(ttk::Pixels::nearest((146.0 - (28.0 / 1.5)) + 9.0) * 1.5, 205.0);
    EXPECT_DOUBLE_EQ(ttk::Pixels::nearest(10.2) * 1.5, 15.0);
    EXPECT_DOUBLE_EQ(ttk::Pixels::nearest(10.4) * 1.5, 16.0);
}
}
