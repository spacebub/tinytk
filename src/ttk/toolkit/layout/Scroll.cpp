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
#include <typeinfo>

#include "ttk/draw/Pixels.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace ttk {
namespace {
constexpr double STEP = 52.0;
constexpr double SHORTEST = 28.0;
constexpr double GLIDE = 0.045;

}


Scroll::Scroll() {
    // Empty room inside a scroller still answers the wheel. Without this a page
    // of panels would only scroll when the pointer happened to be over a control.
    _takesPointer = true;
}

Widget *Scroll::hold(Ptr child) {
    clear();

    _content = add(std::move(child));

    return _content;
}

bool Scroll::scrollable() const {
    return _reach > _box.h + 1.0;
}

bool Scroll::at_end() const {
    return _offset >= Pixels::floor(std::max(0.0, _reach - _box.h)) - 1.0;
}

void Scroll::refit(Typeface &type, const double lost) {
    if (_content == nullptr) {
        return;
    }

    const bool ending = at_end();
    const double was = _offset;
    const BLRect held = _content->box();
    const BLRect bar = scrollable() ? thumb() : BLRect{};

    _reach = _content->wanted_height(type, std::max({_content->minWidth, 0.0, _box.w}));
    _offset = ending ? _reach : Pixels::nearest(std::max(0.0, _offset - lost));

    if (_gliding && !ending) {
        _goal = std::max(0.0, _goal - lost);
        _via = std::max(0.0, _via - lost);
        _along = std::max(0.0, _along - lost);
    }

    arrange(type);

    // Content laid out for the first time or at a new width has no pixels to move.
    if (!_content->repaints_changes() || held.x != _content->box().x || held.w != _content->box().w) {
        invalidate();

        return;
    }

    slide(was - _offset, bar);
}

void Scroll::carry(const double dy) {
    slide(dy, scrollable() ? thumb() : BLRect{});
}

void Scroll::slide(const double dy, const BLRect &bar) const {
    if (dy == 0.0) {
        return;
    }

    shift(_box, dy);

    // The bar did not move with the content.
    invalidate(BLRect{bar.x, bar.y + dy, bar.w, bar.h}, _box);
    invalidate(scrollable() ? thumb() : BLRect{});
}

BLRect Scroll::lane() const {
    return BLRect{_box.x + _box.w - Theme::lane + 1.0, _box.y, 8.0, _box.h};
}

BLRect Scroll::thumb() const {
    const BLRect track = lane();
    const double tall = std::max(SHORTEST, track.h * (_box.h / std::max(1.0, _reach)));
    const double travel = std::max(0.0, track.h - tall);
    const double over = std::max(1.0, _reach - _box.h);

    return BLRect{
            track.x + ((track.w - 5.0) / 2.0), track.y + (travel * std::clamp(_offset / over, 0.0, 1.0)), 5.0, tall};
}

void Scroll::scroll_to(const double offset) {
    _gliding = false;

    settle(offset);
}

void Scroll::settle(const double offset) {
    // Whole pixels of the window: the content lands crisp, and a scroll is a move of
    // what is on screen rather than a repaint of it.
    const double wanted = Pixels::nearest(std::clamp(offset, 0.0, Pixels::floor(std::max(0.0, _reach - _box.h))));

    if (wanted == _offset) {
        return;
    }

    const double dy = _offset - wanted;
    const BLRect bar = scrollable() ? thumb() : BLRect{};

    _offset = wanted;

    if (root() != nullptr) {
        arrange(root()->type());
    }

    slide(dy, bar);
}

void Scroll::set_reach(const double reach) {
    _reach = reach;
    _offset = std::clamp(_offset, 0.0, Pixels::floor(std::max(0.0, _reach - _box.h)));
}

void Scroll::reveal(const BLRect &wanted) {
    if (wanted.y < _box.y) {
        scroll_to(_offset - (_box.y - wanted.y));
    } else if (wanted.y + wanted.h > _box.y + _box.h) {
        scroll_to(_offset + (wanted.y + wanted.h - _box.y - _box.h));
    }
}

void Scroll::arrange(Typeface &type) {
    if (_content == nullptr) {
        return;
    }

    // The bar is drawn over the content, not beside it: taking width would relay
    // the page out the moment the bar appeared, and lay it out again the moment it
    // went. Every content here keeps a margin wider than the bar.
    const double room = std::max({_content->minWidth, 0.0, _box.w});

    _reach = _content->wanted_height(type, room);

    // A content shorter than the view after a change would leave the offset past
    // the end.
    _offset = std::clamp(_offset, 0.0, Pixels::floor(std::max(0.0, _reach - _box.h)));

    _content->place(BLRect{_box.x, _box.y - _offset, room, std::max(_reach, _box.h)}, type);

    // A reflow repaints what moved, and the thumb follows the content and the view without moving with either.
    if (const BLRect bar = scrollable() ? thumb() : BLRect{}; !(bar == _bar)) {
        invalidate(_bar);
        invalidate(bar);

        _bar = bar;
    }
}

void Scroll::repaint_moved(const BLRect &was) const {
    if (typeid(*this) != typeid(Scroll) || was.x != _box.x || was.y != _box.y || was.w != _box.w) {
        Widget::repaint_moved(was);

        return;
    }

    const double top = _box.y + std::min(was.h, _box.h);

    invalidate(BLRect{_box.x, top, _box.w, _box.y + std::max(was.h, _box.h) - top});
}

bool Scroll::clips(BLRect &region) const {
    region = _box;

    return true;
}

void Scroll::paint(const Painter &painter) {
    Widget::paint(painter);

    _bar = scrollable() ? thumb() : BLRect{};

    if (!scrollable()) {
        return;
    }

    painter.round(_bar, _bar.w / 2.0, Theme::alpha(Theme::palette().borderStrong, _dragging ? 0.9 : 0.45));
}

bool Scroll::wheel(const double steps, const Pointer & /*at*/) {
    if (!scrollable()) {
        return false;
    }

    if (!_gliding) {
        _gliding = true;
        _goal = _offset;
        _via = _offset;
        _along = _offset;
        _glided = now();
    }

    _goal = std::clamp(_goal - (steps * STEP), 0.0, Pixels::floor(std::max(0.0, _reach - _box.h)));
    wake();

    return true;
}

bool Scroll::advance(const double now) {
    if (!_gliding) {
        return false;
    }

    // Two stages, so the speed builds from nothing and dies away rather than
    // jumping at every turn of the wheel.
    const double step = 1.0 - std::exp(-std::clamp(now - _glided, 0.0, 0.05) / GLIDE);

    _glided = now;
    _via += (_goal - _via) * step;
    _along += (_via - _along) * step;

    if (std::abs(_goal - _along) < 0.5 && std::abs(_goal - _via) < 0.5) {
        _via = _goal;
        _along = _goal;
        _gliding = false;
    }

    settle(_along);

    return _gliding;
}

Widget *Scroll::at(const double x, const double y) {
    if (!visible() || !holds(x, y)) {
        return nullptr;
    }

    // The lane is answered before anything under it.
    if (scrollable() && x >= lane().x) {
        return this;
    }

    return Widget::at(x, y);
}

bool Scroll::press(const Pointer &at) {
    if (!scrollable() || at.x < lane().x) {
        return false;
    }

    const BLRect bar = thumb();

    if (at.y < bar.y || at.y >= bar.y + bar.h) {
        // A press on the track jumps a page.
        scroll_to(_offset + (at.y < bar.y ? -_box.h : _box.h));

        return true;
    }

    _dragging = true;
    _grabbed = bar.y - lane().y;
    _from = at.y;

    invalidate(thumb());

    return true;
}

void Scroll::release(const Pointer & /*at*/) {
    if (_dragging) {
        _dragging = false;

        invalidate(thumb());
    }
}

void Scroll::drag(const Pointer &at) {
    if (!_dragging) {
        return;
    }

    const BLRect track = lane();
    const double tall = thumb().h;
    const double travel = std::max(1.0, track.h - tall);
    const double over = std::max(0.0, _reach - _box.h);

    scroll_to(std::clamp((_grabbed + at.y - _from) / travel, 0.0, 1.0) * over);
}
}
