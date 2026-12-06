// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cmath>

#include "ttk/toolkit/Compose.h"
#include "ttk/draw/Pixels.h"
#include "ttk/draw/Theme.h"

namespace ttk {
namespace {
BLRect to_pixels(const BLRect &region, const double scale) {
    return BLRect{region.x * scale, region.y * scale, region.w * scale, region.h * scale};
}

// Every pixel the region touches, in the units the tree is laid out in.
BLRectI to_units(const BLRectI &region, const double scale) {
    const auto left = static_cast<int>(std::floor(region.x / scale));
    const auto top = static_cast<int>(std::floor(region.y / scale));
    const auto right = static_cast<int>(std::ceil((region.x + region.w) / scale));
    const auto bottom = static_cast<int>(std::ceil((region.y + region.h) / scale));

    return BLRectI{left, top, right - left, bottom - top};
}
}

std::size_t compose(Root &root, Surface &surface, const double scale) {
    Pixels::set_scale(scale);

    root.settle();

    // A frame repainted whole has no pixels worth moving.
    if (root.whole()) {
        surface.damage_all();
    }

    for (const Root::Shift &moved : root.take_shifts()) {
        const double dy = moved.dy * scale;
        const double pixels = std::round(dy);

        // The edges land where the clips of the tree snap them. A move off whole pixels is repainted instead.
        if (std::abs(dy - pixels) < 1e-6) {
            const auto edge = [scale](const int at) { return static_cast<int>(std::lround(at * scale)); };
            const int left = edge(moved.region.x);
            const int top = edge(moved.region.y);

            surface.shift(BLRectI{left,
                                  top,
                                  edge(moved.region.x + moved.region.w) - left,
                                  edge(moved.region.y + moved.region.h) - top},
                          static_cast<int>(pixels));
        } else {
            surface.damage(to_pixels(BLRect{static_cast<double>(moved.region.x),
                                            static_cast<double>(moved.region.y),
                                            static_cast<double>(moved.region.w),
                                            static_cast<double>(moved.region.h)},
                                     scale));
        }
    }

    // Root moved its own pending regions with the pixels, so they go in after the moves.
    for (const BLRect &region : root.take()) {
        surface.damage(to_pixels(region, scale));
    }

    if (!surface.dirty()) {
        return 0;
    }

    BLContext &context = surface.context();
    std::size_t painted = 0;

    for (const BLRectI &region : surface.regions()) {
        context.save();
        context.clip_to_rect(region);
        context.fill_rect(BLRect{static_cast<double>(region.x),
                                 static_cast<double>(region.y),
                                 static_cast<double>(region.w),
                                 static_cast<double>(region.h)},
                          Theme::palette().background);

        if (scale != 1.0) {
            context.scale(scale);
        }

        root.paint(context, scale == 1.0 ? region : to_units(region, scale));

        context.restore();

        painted += static_cast<std::size_t>(region.w) * static_cast<std::size_t>(region.h);
    }

    return painted;
}
}
