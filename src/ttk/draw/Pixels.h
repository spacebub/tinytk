// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_DRAW_PIXELS_H
#define TTK_DRAW_PIXELS_H


#include <atomic>

#include <blend2d/blend2d.h>

//! The pixel grid of the window at the display scale that \ref compose() records.
namespace ttk::Pixels {

namespace detail {
// Read by drawing that may run off the interface thread, on a context of its own that is never on the grid.
inline std::atomic<double> display{1.0};
}

//! Sets the display scale, the pixels of the window that one logical pixel covers. Call it on the interface thread.
inline void set_scale(const double scale) {
    detail::display.store(scale, std::memory_order_relaxed);
}

//! Returns the display scale last set, 1 until then.
[[nodiscard]] inline double scale() {
    return detail::display.load(std::memory_order_relaxed);
}

//! Returns `at` logical pixels moved to the nearest whole pixel of the window at the display scale.
//!
//! A position a scroll moved by whole window pixels keeps the same rounding, as the noise of binary fractions is
//! dropped first. Use it for a position a widget rounds itself, such as the corner of a sheet it blits.
[[nodiscard]] double nearest(double at);

//! Returns `at` logical pixels moved down to a whole pixel of the window at the display scale.
[[nodiscard]] double floor(double at);

//! While alive, makes a context that is on the grid at a scale other than 1 draw in pixels of the window.
//!
//! A context is on the grid while its transform is the display scale and a translation, as for any widget in a
//! frame. Anything else, such as a dialog growing into place, draws as it is transformed.
//! The transform is set to the identity and put back by the destructor. Convert what is drawn meanwhile with the
//! methods here. A context off the grid is left alone, the guard tests false, and the methods return what they
//! are given, give or take the noise \ref point() drops, so a caller draws the same way either way.
class Window {
public:
    // Inline, so the guard costs a load and a compare where the display is not scaled.
    explicit Window(BLContext &context) : _context(context) {
        if (scale() != 1.0) {
            enter();
        }
    }

    ~Window() {
        if (_on) {
            _context.set_transform(_saved);
        }
    }

    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;
    Window(Window &&) = delete;
    Window &operator=(Window &&) = delete;

    //! Tests whether the context was moved to window pixels.
    explicit operator bool() const { return _on; }

    //! Returns the pixels that one logical pixel covers.
    [[nodiscard]] double factor() const { return _at.m00; }

    //! Returns the transform the context had, which maps logical pixels to window pixels. Set it, translated, on
    //! an offscreen context to draw a sheet that lands on the same pixels.
    [[nodiscard]] const BLMatrix2D &transform() const { return _at; }

    //! Returns `point` in window pixels, as the transform placed it, without the noise of binary fractions.
    [[nodiscard]] BLPoint point(BLPoint point) const;

    //! Returns `box` in window pixels, with its edges on whole pixels.
    //!
    //! Each edge goes to the nearest pixel edge. A side from 1 to 3 pixels across instead keeps its near edge and
    //! the whole pixels it covers, so lines of one width come out alike wherever they sit. A side under a pixel is
    //! left as it is. Drawn in window pixels rather than turned back into logical ones, the edges stay exact.
    [[nodiscard]] BLRect box(const BLRect &box) const;

    //! Returns the width of a line `width` logical pixels thick in window pixels: the whole pixels it covers, at
    //! least 1. A line under a pixel keeps its width.
    [[nodiscard]] double line(double width) const;

private:
    void enter();

    BLContext &_context;
    BLMatrix2D _at = BLMatrix2D::make_identity();
    BLMatrix2D _saved = BLMatrix2D::make_identity();
    bool _on = false;
};

}


#endif //TTK_DRAW_PIXELS_H
