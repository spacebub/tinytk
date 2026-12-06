// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "support/Canvas.h"
#include "toolkit/Probe.h"
#include "ttk/draw/Surface.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Compose.h"
#include "ttk/toolkit/Painter.h"
#include "ttk/toolkit/Root.h"

namespace {
constexpr int WIDTH = 160;
constexpr int HEIGHT = 100;
constexpr std::size_t WINDOW = static_cast<std::size_t>(WIDTH) * HEIGHT;

constexpr std::uint32_t RGB = 0x00ffffff;
constexpr std::uint32_t RED = 0xffff0000;
constexpr std::uint32_t BLUE = 0xff0000ff;

constexpr int ROW = 10;

// Rows of distinct colours scrolled up by `offset` pixels, so a moved pixel shows where it came from.
class Stripes final : public ttk::Widget {
public:
    int offset = 0;
    int marked = -1;

    void paint(const ttk::Painter &painter) override {
        const int rows = (static_cast<int>(_box.h) / ROW) + 2;
        const int first = offset / ROW;

        for (int at = first; at < first + rows; ++at) {
            const BLRect band{_box.x, _box.y + (at * ROW) - offset, _box.w, ROW};
            const auto shade = static_cast<std::uint32_t>((at * 37) % 256);

            painter.fill(band, BLRgba32(at == marked ? RED : 0xff000000U | (shade << 8U) | (255U - shade)));
        }
    }
};

std::uint32_t rgb(const std::uint32_t pixel) {
    return pixel & RGB;
}

class Composed : public ::testing::Test {
protected:
    tests::Canvas canvas{WIDTH, HEIGHT};

    Stripes *stripes() {
        auto *made = canvas.root().content()->append(std::make_unique<Stripes>());

        canvas.root().relayout();
        canvas.frame();

        return made;
    }

    tests::Probe *probe(const BLRect &box, const std::uint32_t tone) {
        tests::Probe *made = tests::mount(canvas.root().layer(ttk::Root::POPUPS), box, tests::fonts());

        made->tone = BLRgba32(tone);

        return made;
    }
};

TEST_F(Composed, FirstFramePaintsTheWholeWindow) {
    EXPECT_EQ(canvas.frame(), WINDOW);
}

TEST_F(Composed, NothingDirtyPaintsNothing) {
    canvas.frame();

    EXPECT_EQ(canvas.frame(), 0U);
    EXPECT_EQ(ttk::compose(canvas.root(), canvas.surface()), 0U);
}

TEST_F(Composed, ReturnsThePixelsOfTheDamage) {
    canvas.frame();
    canvas.root().damage({10, 10, 20, 20});

    EXPECT_EQ(canvas.frame(), 400U);
}

TEST_F(Composed, FractionalDamageIsRoundedOutToPixels) {
    canvas.frame();
    canvas.root().damage({10.5, 10.5, 5, 5});

    EXPECT_EQ(canvas.frame(), 36U);
}

TEST_F(Composed, DamageOutsideTheWindowPaintsNothing) {
    canvas.frame();
    canvas.root().damage({WIDTH + 5.0, 0, 20, 20});

    EXPECT_EQ(canvas.frame(), 0U);
}

TEST(Compose, DistantDamageIsPaintedApart) {
    tests::Canvas canvas(400, 240);

    canvas.frame();
    canvas.root().damage({0, 0, 2, 2});
    canvas.root().damage({398, 238, 2, 2});

    EXPECT_EQ(canvas.frame(), 8U) << "two corners were merged into a larger repaint";
}

TEST_F(Composed, WholeWindowDamagePaintsTheWindowOnce) {
    canvas.frame();
    canvas.root().damage({0, 0, 10, 10});
    canvas.root().damage_all();
    canvas.root().damage({50, 50, 10, 10});

    EXPECT_EQ(canvas.frame(), WINDOW);
}

TEST_F(Composed, LeavesTheRootClean) {
    canvas.root().damage({10, 10, 20, 20});
    canvas.frame();

    EXPECT_FALSE(canvas.root().dirty());
    EXPECT_FALSE(canvas.surface().dirty()) << "presenting left damage on the surface";
}

TEST_F(Composed, SettlesAPendingLayout) {
    canvas.frame();

    const auto *child = canvas.root().content()->append(std::make_unique<tests::Probe>());

    canvas.root().relayout();

    EXPECT_EQ(canvas.frame(), WINDOW);
    EXPECT_TRUE(tests::same(child->box(), BLRect{0, 0, WIDTH, HEIGHT}));
}

TEST_F(Composed, FillsUncoveredPixelsWithTheThemeBackground) {
    canvas.frame();

    const std::uint32_t background = rgb(ttk::Theme::palette().background.value);

    EXPECT_EQ(rgb(canvas.at(0, 0)), background);
    EXPECT_EQ(rgb(canvas.at(WIDTH - 1, HEIGHT - 1)), background);
}

TEST_F(Composed, PaintsTheTreeOverTheBackground) {
    canvas.frame();
    probe({10, 10, 20, 20}, RED);
    canvas.root().damage({0, 0, 50, 50});
    canvas.frame();

    EXPECT_EQ(rgb(canvas.at(15, 15)), rgb(RED));
    EXPECT_EQ(rgb(canvas.at(35, 35)), rgb(ttk::Theme::palette().background.value));
}

TEST_F(Composed, RepaintsOnlyWhatIsDamaged) {
    tests::Probe *box = probe({10, 10, 40, 40}, RED);

    canvas.frame();
    box->tone = BLRgba32(BLUE);
    canvas.root().damage({10, 10, 20, 40});
    canvas.frame();

    EXPECT_EQ(rgb(canvas.at(15, 20)), rgb(BLUE));
    EXPECT_EQ(rgb(canvas.at(35, 20)), rgb(RED)) << "pixels outside the damage were repainted";
}

TEST_F(Composed, DamagedRegionIsClearedBeforePainting) {
    tests::Probe *box = probe({10, 10, 40, 40}, RED);

    canvas.frame();
    box->set_visible(false);
    canvas.frame();

    EXPECT_EQ(rgb(canvas.at(20, 20)), rgb(ttk::Theme::palette().background.value)) << "a hidden widget's pixels stayed";
}

TEST_F(Composed, PartialRepaintMatchesAFullOne) {
    tests::Probe *one = probe({10, 10, 40, 40}, RED);

    probe({30, 30, 40, 40}, BLUE);
    canvas.frame();
    one->tone = BLRgba32(0xff00ff00);
    one->invalidate();
    canvas.frame();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(Composed, AShiftMovesPixelsWithoutRepaintingThem) {
    Stripes *rows = stripes();
    const std::uint32_t below = canvas.at(5, 25);

    rows->offset = 5;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -5));

    EXPECT_EQ(canvas.frame(), 0U) << "a bare move repainted pixels";
    EXPECT_EQ(canvas.at(5, 20), below) << "the pixels did not move up";
}

TEST_F(Composed, ShiftsLandBeforeTheRegionsDamagedAfterThem) {
    Stripes *rows = stripes();

    rows->offset = 7;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -7));

    canvas.root().damage({0, HEIGHT - 7.0, WIDTH, 7});

    EXPECT_EQ(canvas.frame(), static_cast<std::size_t>(WIDTH) * 7) << "more than the uncovered strip was painted";
    EXPECT_TRUE(canvas.matches_full()) << "the strip was painted before the move carried it off";
}

TEST_F(Composed, DamagePendingBeforeAShiftMovesWithThePixels) {
    Stripes *rows = stripes();

    rows->marked = 4;
    canvas.root().damage({0, 40, WIDTH, ROW});
    rows->offset = 10;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -10));

    canvas.root().damage({0, HEIGHT - 10.0, WIDTH, 10});
    canvas.frame();

    EXPECT_EQ(rgb(canvas.at(5, 35)), rgb(RED)) << "the marked row was not repainted where it moved to";
    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(Composed, ADownwardShiftMatchesAFullRepaint) {
    Stripes *rows = stripes();

    rows->offset = 30;
    canvas.root().damage_all();
    canvas.frame();
    rows->offset = 18;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, 12));

    canvas.root().damage({0, 0, WIDTH, 12});
    canvas.frame();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(Composed, SeveralShiftsInOneFrameMatchAFullRepaint) {
    Stripes *rows = stripes();

    for (const int step : {3, 4, -2}) {
        rows->offset += step;

        ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -step));

        if (step > 0) {
            canvas.root().damage({0, HEIGHT - static_cast<double>(step), WIDTH, static_cast<double>(step)});
        } else {
            canvas.root().damage({0, 0, WIDTH, static_cast<double>(-step)});
        }
    }

    canvas.frame();

    EXPECT_TRUE(canvas.matches_full());
}

TEST_F(Composed, WholeWindowDamageDropsTheShifts) {
    Stripes *rows = stripes();

    rows->offset = 6;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -6));

    canvas.root().damage_all();

    EXPECT_EQ(canvas.frame(), WINDOW);
    EXPECT_TRUE(canvas.matches_full()) << "a move was applied over a whole repaint";
}

TEST_F(Composed, AShiftOfPartOfTheWindowLeavesTheRestAlone) {
    const Stripes *rows = stripes();
    const std::uint32_t outside = canvas.at(100, 30);
    const std::uint32_t moving = canvas.at(10, 30);

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, 50, HEIGHT}, -10));

    canvas.frame();

    EXPECT_EQ(canvas.at(100, 30), outside);
    EXPECT_EQ(canvas.at(10, 20), moving);
}

TEST_F(Composed, ComposeIntoASecondSurfacePaintsItWhole) {
    stripes();

    ttk::Surface other;

    ASSERT_TRUE(other.attach(WIDTH, HEIGHT));

    canvas.root().damage_all();

    EXPECT_EQ(ttk::compose(canvas.root(), other), WINDOW);

    other.present();
    other.detach();
}

std::vector<std::uint32_t> pixels_of(const ttk::Surface &surface) {
    BLImageData data{};
    std::vector<std::uint32_t> out;

    if (surface.image().get_data(&data) != BL_SUCCESS) {
        return out;
    }

    for (int y = 0; y < data.size.h; ++y) {
        const auto *row = reinterpret_cast<const std::uint32_t *>(static_cast<const std::uint8_t *>(data.pixel_data)
                                                                  + (static_cast<std::ptrdiff_t>(y) * data.stride));

        out.insert(out.end(), row, row + data.size.w);
    }

    return out;
}

std::uint32_t pixel_of(const ttk::Surface &surface, const int x, const int y) {
    return rgb(pixels_of(surface)[(static_cast<std::size_t>(y) * surface.width()) + x]);
}

// A surface `scale` times the canvas, painted whole from the canvas root.
class Scaled {
public:
    Scaled(tests::Canvas &canvas, const double scale) : _canvas(canvas), _scale(scale) {
        _surface.attach(static_cast<int>(WIDTH * scale), static_cast<int>(HEIGHT * scale));
    }

    ~Scaled() { _surface.detach(); }

    Scaled(const Scaled &) = delete;
    Scaled &operator=(const Scaled &) = delete;
    Scaled(Scaled &&) = delete;
    Scaled &operator=(Scaled &&) = delete;

    ttk::Surface &surface() { return _surface; }

    std::size_t frame() {
        const std::size_t painted = ttk::compose(_canvas.root(), _surface, _scale);

        _surface.present();

        return painted;
    }

    bool matches_full() {
        Scaled fresh(_canvas, _scale);

        _canvas.root().damage_all();
        fresh.frame();

        return pixels_of(fresh.surface()) == pixels_of(_surface);
    }

private:
    tests::Canvas &_canvas;
    ttk::Surface _surface;
    double _scale;
};

TEST_F(Composed, AScaledSurfacePaintsTheTreeAtItsScale) {
    probe({10, 10, 20, 20}, RED);

    Scaled scaled(canvas, 2.0);

    EXPECT_EQ(scaled.frame(), WINDOW * 4);

    const std::uint32_t background = rgb(ttk::Theme::palette().background.value);

    EXPECT_EQ(pixel_of(scaled.surface(), 20, 20), rgb(RED));
    EXPECT_EQ(pixel_of(scaled.surface(), 59, 59), rgb(RED));
    EXPECT_EQ(pixel_of(scaled.surface(), 19, 19), background);
    EXPECT_EQ(pixel_of(scaled.surface(), 60, 60), background);
}

TEST_F(Composed, ScaledDamageCoversTheScaledPixels) {
    Scaled scaled(canvas, 2.0);

    scaled.frame();
    canvas.root().damage({10, 10, 20, 20});

    EXPECT_EQ(scaled.frame(), 1600U);
}

TEST_F(Composed, AShiftAtAWholeScaleMatchesAFullRepaint) {
    Stripes *rows = stripes();
    Scaled scaled(canvas, 2.0);

    scaled.frame();
    rows->offset = 7;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -7));

    canvas.root().damage({0, HEIGHT - 7.0, WIDTH, 7});

    EXPECT_EQ(scaled.frame(), static_cast<std::size_t>(WIDTH) * 7 * 4) << "the move was repainted";
    EXPECT_TRUE(scaled.matches_full());
}

TEST_F(Composed, AShiftAtAFractionalScaleIsRepainted) {
    Stripes *rows = stripes();
    Scaled scaled(canvas, 1.5);

    scaled.frame();
    rows->offset = 7;

    ASSERT_TRUE(canvas.root().shift(rows, {0, 0, WIDTH, HEIGHT}, -7));

    canvas.root().damage({0, HEIGHT - 7.0, WIDTH, 7});
    scaled.frame();

    EXPECT_TRUE(scaled.matches_full());
}

TEST_F(Composed, AScaledClipCutByTheDamageMatchesAFullRepaint) {
    tests::Probe *holder = probe({0, 0, WIDTH, HEIGHT}, 0);

    holder->clipping = true;
    holder->clipRegion = BLRect{0, 0, WIDTH, 41};
    tests::mount(holder, {0, 0, WIDTH, HEIGHT}, tests::fonts())->tone = BLRgba32(RED);

    Scaled scaled(canvas, 1.5);

    scaled.frame();

    // The clip ends at 61.5 window pixels and the damage starts at row 61, so only a sliver of the clip is damaged.
    canvas.root().damage({0, 41, WIDTH, 10});
    scaled.frame();

    EXPECT_TRUE(scaled.matches_full());
}
}
