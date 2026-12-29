// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <cmath>

#include "ttk/draw/Pixels.h"

namespace ttk::Pixels {
namespace {
// `at` window pixels without the noise of binary fractions. A scroll offset such as 26/3 is not exact, and an edge
// on a half pixel would round up in one frame and down in the next.
double exact(const double at) {
    return std::round(at * 4096.0) / 4096.0;
}

bool on_grid(const BLMatrix2D &at, const double scale) {
    return at.m00 == scale && at.m11 == scale && at.m01 == 0.0 && at.m10 == 0.0;
}

void snap_side(double &from, double &size) {
    if (size < 1.0) {
        return;
    }

    const double near = std::round(exact(from));

    size = size < 3.0 ? std::floor(exact(size)) : std::round(exact(from + size)) - near;
    from = near;
}

BLRect to_window(const BLMatrix2D &at, const BLRect &box) {
    BLRect out{(box.x * at.m00) + at.m20, (box.y * at.m11) + at.m21, box.w * at.m00, box.h * at.m11};

    snap_side(out.x, out.w);
    snap_side(out.y, out.h);

    return out;
}
}

double nearest(const double at) {
    const double scale = Pixels::scale();

    return std::floor(exact(at * scale) + 0.5) / scale;
}

double floor(const double at) {
    const double scale = Pixels::scale();

    return std::floor(exact(at * scale)) / scale;
}

void Window::enter() {
    _on = on_grid(_context.final_transform(), Pixels::scale());

    if (_on) {
        _at = _context.final_transform();
        _saved = _context.user_transform();
        _context.reset_transform();
    }
}

BLPoint Window::point(const BLPoint point) const {
    return BLPoint{exact((point.x * _at.m00) + _at.m20), exact((point.y * _at.m11) + _at.m21)};
}

BLRect Window::box(const BLRect &box) const {
    return _on ? to_window(_at, box) : box;
}

double Window::line(const double width) const {
    if (!_on) {
        return width;
    }

    const double pixels = width * _at.m00;

    return pixels < 1.0 ? pixels : std::floor(pixels);
}
}
