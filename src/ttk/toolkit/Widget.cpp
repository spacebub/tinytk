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
#include <ranges>
#include <typeinfo>

#include "ttk/draw/Pixels.h"
#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/Widget.h"

namespace ttk {
namespace {

// Narrows `region` to `clip`, and answers false when nothing of it is left.
bool narrow(BLRect &region, const BLRect &clip) {
    const double left = std::max(region.x, clip.x);
    const double top = std::max(region.y, clip.y);
    const double right = std::min(region.x + region.w, clip.x + clip.w);
    const double bottom = std::min(region.y + region.h, clip.y + clip.h);

    if (right <= left || bottom <= top) {
        return false;
    }

    region = BLRect{left, top, right - left, bottom - top};

    return true;
}

// Whether the widget and every widget above it are visible, so that its pixels can be on screen.
bool shown(const Widget *widget) {
    for (; widget != nullptr; widget = widget->parent()) {
        if (!widget->visible()) {
            return false;
        }
    }

    return true;
}

}

Widget::Widget() : _revision(Theme::revision()) {
}

Widget *Widget::add(Ptr child) {
    Widget *raw = child.get();

    raw->_parent = this;
    raw->attach(_root);

    _children.push_back(std::move(child));

    return raw;
}

void Widget::clear() {
    Root *root = _root;

    if (root != nullptr) {
        for (const Ptr &child : _children) {
            // What it drew is repainted, since nothing else asks for that area again.
            if (child->visible()) {
                child->invalidate();
            }

            root->forget(child.get());
        }
    }

    _children.clear();
}

void Widget::erase(const Widget *child) {
    const auto found = std::ranges::find_if(_children, [child](const Ptr &held) { return held.get() == child; });

    if (found == _children.end()) {
        return;
    }

    if (_root != nullptr) {
        if ((*found)->visible()) {
            (*found)->invalidate();
        }

        _root->forget(found->get());
    }

    _children.erase(found);
}

void Widget::attach(Root *root) {
    _root = root;

    if (_revision != Theme::revision()) {
        _revision = Theme::revision();

        restyle();
    }

    for (const Ptr &child : _children) {
        child->attach(root);
    }
}

void Widget::place(const BLRect &box, Typeface &type) {
    const bool moving = _root != nullptr && _root->reflowing()
                        && (box.x != _box.x || box.y != _box.y || box.w != _box.w || box.h != _box.h) && shown(this);
    const BLRect was = moving ? drawn() : BLRect{};

    _box = box;

    moved();
    arrange(type);

    if (moving) {
        repaint_moved(was);
    }
}

void Widget::repaint_moved(const BLRect &was) const {
    if (typeid(*this) == typeid(Widget)) {
        return;
    }

    invalidate(was);
    invalidate();
}

void Widget::rearrange() const {
    invalidate();

    if (_root == nullptr) {
        return;
    }

    // The topmost ancestor is the page or a layer, which paints nothing of its own.
    for (const Widget *up = _parent; up != nullptr && up->_parent != nullptr; up = up->_parent) {
        up->repaint_moved(up->drawn());
    }

    _root->reflow();
}

double Widget::natural_width(Typeface &type) {
    if (fixedWidth >= 0.0) {
        return fixedWidth;
    }

    double widest = 0.0;

    for (const Ptr &child : _children) {
        if (child->visible()) {
            widest = std::max(widest, child->natural_width(type));
        }
    }

    return widest;
}

double Widget::natural_height(Typeface &type, const double width) {
    if (fixedHeight >= 0.0) {
        return fixedHeight;
    }

    double tallest = 0.0;

    for (const Ptr &child : _children) {
        if (child->visible()) {
            tallest = std::max(tallest, child->natural_height(type, width));
        }
    }

    return tallest;
}

// A plain widget stacks its children on itself. Only a layout gives them places of
// their own.
void Widget::arrange(Typeface &type) {
    const bool sliding = _root != nullptr && _root->reflowing();

    for (const Ptr &child : _children) {
        if (child->visible() || !sliding) {
            child->place(_box, type);
        }
    }
}

void Widget::set_visible(const bool value) {
    if (_visible == value) {
        return;
    }

    invalidate();

    _visible = value;

    if (_root != nullptr) {
        _root->relayout();
    }
}

void Widget::set_enabled(const bool value) {
    if (_enabled == value) {
        return;
    }

    _enabled = value;

    invalidate();
}

bool Widget::focused() const {
    return _root != nullptr && _root->focused() == this;
}

void Widget::paint(const Painter &painter) {
    for (const Ptr &child : _children) {
        if (!child->visible() || !painter.needed(child->drawn())) {
            continue;
        }

        BLRect region{};

        if (child->clips(region)) {
            painter.push(region);
            child->paint(painter);
            painter.pop();
        } else {
            child->paint(painter);
        }
    }
}

bool Widget::clips(BLRect & /*unused*/) const {
    return false;
}

bool Widget::in_view(BLRect &region) const {
    for (const Widget *above = _parent; above != nullptr; above = above->_parent) {
        BLRect limit{};

        if (above->clips(limit) && !narrow(region, limit)) {
            return false;
        }
    }

    return true;
}

void Widget::invalidate() const {
    invalidate(drawn());
}

void Widget::invalidate(const BLRect &region) const {
    if (_root == nullptr) {
        return;
    }

    // Clipped by every scroller on the way up: a row scrolled out of view has a
    // box, and repainting it would scribble over whatever is there now.
    if (BLRect wanted = region; in_view(wanted)) {
        _root->damage(wanted);
    }
}

void Widget::invalidate(const BLRect &region, const BLRect &clip) const {
    BLRect wanted = region;

    if (narrow(wanted, clip)) {
        invalidate(wanted);
    }
}

void Widget::shift(const BLRect &region, const double dy) const {
    // What is on screen where a hidden widget lies belongs to another.
    if (_root == nullptr || dy == 0.0 || !shown(this)) {
        return;
    }

    BLRect view = region;

    if (!in_view(view)) {
        return;
    }

    const double bare = std::abs(dy);

    if (bare >= view.h || !_root->shift(this, view, dy)) {
        _root->damage(view);

        return;
    }

    // Root::shift moves the whole pixels inside the view. Left over are the part row or column at each edge, and at
    // a fractional display scale the row where the two grids round apart.
    const double still = Pixels::scale() == 1.0 ? 0.0 : 1.0;
    const double left = std::ceil(view.x);
    const double right = std::floor(view.x + view.w);
    const double top = std::ceil(view.y) + (dy > 0.0 ? bare : still);
    const double bottom = std::floor(view.y + view.h) - (dy < 0.0 ? bare : still);

    _root->damage(BLRect{view.x, view.y, view.w, top - view.y});
    _root->damage(BLRect{view.x, bottom, view.w, view.y + view.h - bottom});
    _root->damage(BLRect{view.x, view.y, left - view.x, view.h});
    _root->damage(BLRect{right, view.y, view.x + view.w - right, view.h});
}

bool Widget::press(const Pointer & /*unused*/) {
    return false;
}

void Widget::drag(const Pointer & /*unused*/) {
}

void Widget::release(const Pointer & /*unused*/) {
}

void Widget::enter() {
    _hovered = true;

    invalidate(lit_box());
}

void Widget::leave() {
    _hovered = false;
    _pressed = false;

    invalidate(lit_box());
}

void Widget::hover(const Pointer & /*unused*/) {
}

void Widget::within(bool /*unused*/) {
}

bool Widget::holds_pointer() const {
    for (const Widget *up = _root == nullptr ? nullptr : _root->hovered(); up != nullptr; up = up->_parent) {
        if (up == this) {
            return true;
        }
    }

    return false;
}

bool Widget::wheel(double /*unused*/, const Pointer & /*unused*/) {
    return false;
}

bool Widget::wheel_sideways(double /*unused*/, const Pointer & /*unused*/) {
    return false;
}

bool Widget::key(const Key & /*unused*/) {
    return false;
}

void Widget::wrote(const std::string & /*unused*/) {
}

bool Widget::drag_files(const Pointer & /*unused*/) {
    return false;
}

void Widget::drag_files_ended() {
}

bool Widget::drop_files(const std::vector<std::string> & /*unused*/, const Pointer & /*unused*/) {
    return false;
}

void Widget::gained_focus() {
    invalidate();
}

void Widget::lost_focus() {
    invalidate();
}

Widget *Widget::at(const double x, const double y) {
    if (!_visible || !holds(x, y)) {
        return nullptr;
    }

    BLRect region{};

    if (clips(region) && (x < region.x || x >= region.x + region.w || y < region.y || y >= region.y + region.h)) {
        return nullptr;
    }

    for (const auto &child : std::views::reverse(_children)) {
        if (Widget *found = child->at(x, y); found != nullptr) {
            return found;
        }
    }

    // Anything with a hint can be rested on, whether or not it answers a press.
    return (_takesPointer || !hint.empty()) && _enabled ? this : nullptr;
}

// A size a parent has set outright wins over the floor: the floor is what the
// widget asks for when it is left to size itself, and a row splitting itself in
// half has already decided.
double Widget::wanted_width(Typeface &type) {
    return fixedWidth >= 0.0 ? fixedWidth : std::max(minWidth, natural_width(type));
}

double Widget::wanted_height(Typeface &type, const double width) {
    return fixedHeight >= 0.0 ? fixedHeight : std::max(minHeight, natural_height(type, width));
}

Cursor Widget::cursor_at(double /*unused*/, double /*unused*/) const {
    return cursor;
}

bool Widget::holds(const double x, const double y) const {
    return x >= _box.x && x < _box.x + _box.w && y >= _box.y && y < _box.y + _box.h;
}

bool Widget::advance(double /*unused*/) {
    return false;
}

void Widget::wake() const {
    if (_root != nullptr) {
        _root->live(const_cast<Widget *>(this));
    }
}

bool Widget::sleep_until(const double when) const {
    if (_root != nullptr) {
        _root->wake_at(const_cast<Widget *>(this), when);
    }

    return false;
}

double Widget::now() const {
    return _root != nullptr ? _root->now() : 0.0;
}
}
