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
#include <optional>
#include <string>
#include <utility>

#include "ttk/draw/Pixels.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/controls/TextView.h"
#include "ttk/toolkit/layout/Scroll.h"
#include "ttk/util/Clipboard.h"
#include "ttk/util/Desktop.h"

namespace ttk {
TextView::TextView() {
    _takesPointer = true;
    cursor = Cursor::Text;
}

void TextView::unwrap() {
    if (_rich || _wrapped) {
        invalidate();
    }

    _rich.reset();
    _spans.clear();

    if (_wrapped) {
        _rows.clear();
        _run.clear();
        _wrapped = false;
        _folded = -1.0;
    }
}

void TextView::add_rows(std::vector<std::string> rows) {
    if (rows.empty()) {
        return;
    }

    unwrap();

    const size_t first = _rows.size();

    _rows.insert(_rows.end(), std::make_move_iterator(rows.begin()), std::make_move_iterator(rows.end()));
    _open = false;

    clamp();
    invalidate_rows(first, _rows.size() - 1);
}

void TextView::append(std::string_view text) {
    if (text.empty()) {
        return;
    }

    unwrap();

    const size_t first = _open ? _rows.size() - 1 : _rows.size();

    while (!text.empty()) {
        const size_t at = text.find('\n');
        std::string_view piece = text.substr(0, at);

        if (at != std::string_view::npos && piece.ends_with('\r')) {
            piece.remove_suffix(1);
        }

        if (!_open) {
            _rows.emplace_back();
        }

        if (const size_t back = piece.rfind('\r'); back != std::string_view::npos) {
            _rows.back().assign(piece.substr(back + 1));
        } else {
            _rows.back().append(piece);
        }

        _open = at == std::string_view::npos;

        if (_open) {
            break;
        }

        text.remove_prefix(at + 1);
    }

    clamp();
    invalidate_rows(first, _rows.size() - 1);
}

void TextView::drop_rows(size_t count) {
    if (_wrapped) {
        return;
    }

    count = std::min(count, _rows.size());

    if (count == 0) {
        return;
    }

    _rows.erase(_rows.begin(), _rows.begin() + static_cast<std::ptrdiff_t>(count));
    _open = _open && !_rows.empty();

    // A selection follows the rows it was on, and what was on the dropped ones is
    // gathered at the top.
    const auto lift = [count](Spot &spot) {
        spot = spot.row >= count ? Spot{.row = spot.row - count, .at = spot.at} : Spot{};
    };

    lift(_anchor);
    lift(_caret);

    clamp();

    auto *view = dynamic_cast<Scroll *>(parent());

    if (view != nullptr && view->content() == this && root() != nullptr) {
        view->carry(-static_cast<double>(count) * row_height(root()->type()));
    } else {
        invalidate();
    }
}

void TextView::set_rows(std::vector<std::string> rows) {
    if (_rich) {
        _rich.reset();
    } else if (_rows == rows && !_wrapped) {
        return;
    }

    _rows = std::move(rows);
    _spans.clear();
    _run.clear();
    _wrapped = false;
    _open = false;
    _folded = -1.0;

    clamp();
    invalidate();
}

void TextView::set_run(const std::string_view run) {
    if (_wrapped && _run == run) {
        return;
    }

    _rich.reset();
    _run = run;
    _wrapped = true;
    _open = false;
    _folded = -1.0;

    clear_selection();
    invalidate();
}

void TextView::set_rich(RichText text) {
    _rows.clear();
    _spans.clear();
    _run.clear();
    _wrapped = false;
    _open = false;
    _folded = -1.0;
    _rich = std::make_unique<RichText>(std::move(text));

    clear_selection();
    invalidate();
}

size_t TextView::rows() const {
    if (_rich) {
        return _rich->_lines.size();
    }

    return _rows.size();
}

TextView *TextView::face(const int weight, const float size) {
    _weight = weight;
    _size = size;
    _folded = -1.0;
    invalidate();

    return this;
}

TextView *TextView::ink(std::function<BLRgba32(size_t)> pick) {
    _ink = std::move(pick);
    invalidate();

    return this;
}

const BLFont &TextView::font(Typeface &type) const {
    return type.at(_weight, _size);
}

double TextView::row_height(Typeface &type) const {
    return Pixels::nearest(type.line_height(font(type)));
}

void TextView::invalidate_rows(const size_t first, const size_t last) const {
    if (root() == nullptr) {
        return;
    }

    double top = 0.0;
    double bottom = 0.0;

    if (_rich) {
        if (last >= _rich->_lines.size()) {
            invalidate();

            return;
        }

        top = _rich->_lines[first].bandTop;
        bottom = _rich->_lines[last].bandBottom;
    } else {
        Typeface &type = root()->type();
        const double step = row_height(type);
        const double bleed = Typeface::bleed(font(type));

        top = (static_cast<double>(first) * step) - bleed;
        bottom = (static_cast<double>(last + 1) * step) + bleed;
    }

    invalidate(BLRect{_box.x, _box.y + top, _box.w, bottom - top});
}

void TextView::refold(Typeface &type, const double width) {
    if (!_wrapped || (_folded == width && !_rows.empty())) {
        return;
    }

    _rows.clear();
    _spans.clear();

    for (const Fold &line : fold_spans(type, font(type), _run, width)) {
        _rows.push_back(line.text);
        _spans.emplace_back(line.from, line.to);
    }

    _folded = width;
}

void TextView::select_all() {
    _anchor = Spot{};
    _caret = _rows.empty() ? Spot{} : Spot{.row = _rows.size() - 1, .at = _rows.back().size()};

    if (_rich) {
        _caret = _rich->end();
    }

    invalidate();
}

void TextView::clear_selection() {
    if (_anchor == _caret) {
        return;
    }

    Spot from;
    Spot to;

    span(from, to);

    _anchor = Spot{};
    _caret = Spot{};

    invalidate_rows(from.row, to.row);
}

void TextView::clamp() {
    if (_rows.empty()) {
        _anchor = Spot{};
        _caret = Spot{};

        return;
    }

    const auto hold = [this](Spot &spot) {
        spot.row = std::min(spot.row, _rows.size() - 1);
        spot.at = std::min(spot.at, _rows[spot.row].size());
    };

    hold(_anchor);
    hold(_caret);
}

void TextView::span(Spot &from, Spot &to) const {
    from = std::min(_anchor, _caret);
    to = std::max(_anchor, _caret);
}

std::string TextView::selection() const {
    Spot from;
    Spot to;

    span(from, to);

    if (from == to) {
        return {};
    }

    if (_rich) {
        return _rich->copy(from, to);
    }

    if (_rows.empty()) {
        return {};
    }

    // A folded run reads back off the run itself, so what comes out is what went in
    // rather than the lines it was broken into.
    if (_wrapped && _spans.size() == _rows.size()) {
        const auto offset_of = [this](const Spot &spot) {
            const auto &[begins, ends] = _spans[std::min(spot.row, _spans.size() - 1)];

            return std::min(begins + spot.at, ends);
        };

        const size_t begins = offset_of(from);
        const size_t ends = offset_of(to);

        return ends > begins ? _run.substr(begins, ends - begins) : std::string();
    }

    std::string out;

    for (size_t row = from.row; row <= to.row && row < _rows.size(); ++row) {
        const std::string &text = _rows[row];
        const size_t begins = row == from.row ? std::min(from.at, text.size()) : 0;
        const size_t ends = row == to.row ? std::min(to.at, text.size()) : text.size();

        if (row != from.row) {
            out += '\n';
        }

        if (ends > begins) {
            out += text.substr(begins, ends - begins);
        }
    }

    return out;
}

double TextView::natural_height(Typeface &type, const double width) {
    if (_rich) {
        return _rich->fold(type, width, _size);
    }

    refold(type, width);

    return static_cast<double>(_rows.size()) * row_height(type);
}

void TextView::arrange(Typeface &type) {
    if (_rich) {
        _rich->fold(type, _box.w, _size);

        return;
    }

    refold(type, _box.w);
}

TextView::Spot TextView::spot_at(Typeface &type, const double x, const double y) const {
    if (_rich) {
        return _rich->spot_at(type, x - _box.x, y - _box.y);
    }

    if (_rows.empty()) {
        return {};
    }

    const double step = row_height(type);
    const auto which = static_cast<long long>((y - _box.y) / std::max(1.0, step));
    const size_t row = std::clamp(which, 0LL, static_cast<long long>(_rows.size()) - 1);

    return Spot{
            .row = row,
            .at = type.nearest(font(type), _rows[row], static_cast<float>(x - _box.x)),
    };
}

void TextView::move_to(const Spot &where, const bool selecting) {
    if (_caret == where && (selecting || _anchor == where)) {
        return;
    }

    // Only a selection shows, and the rows on the side of the anchor look the same when its other end moves.
    if (selecting) {
        invalidate_rows(std::min(_caret.row, where.row), std::max(_caret.row, where.row));
    } else {
        clear_selection();

        _anchor = where;
    }

    _caret = where;
}

bool TextView::press(const Pointer &at) {
    if (root() == nullptr) {
        return false;
    }

    root()->focus(this);

    move_to(spot_at(root()->type(), at.x, at.y), at.shift);

    return true;
}

void TextView::release(const Pointer &at) {
    if (!_rich || _anchor != _caret) {
        return;
    }

    const std::string *link = _rich->link_at(at.x - _box.x, at.y - _box.y);

    if (link == nullptr) {
        return;
    }

    if (!link->starts_with('#')) {
        // A relative path would open against the working directory, and on Windows a path to a program would run it.
        if (link->starts_with("http://") || link->starts_with("https://") || link->starts_with("mailto:")) {
            Desktop::open(*link);
        }

        return;
    }

    const std::optional<double> top = _rich->target(std::string_view(*link).substr(1));

    for (Widget *up = parent(); top && up != nullptr; up = up->parent()) {
        // As tall as the scroller's view, so a jump down lands the heading at its top as a jump up does.
        if (BLRect view{}; up->clips(view)) {
            up->reveal(BLRect{_box.x, _box.y + *top, _box.w, view.h});

            return;
        }
    }
}

Cursor TextView::cursor_at(const double x, const double y) const {
    if (_rich && _rich->link_at(x - _box.x, y - _box.y) != nullptr) {
        return Cursor::Pointer;
    }

    return cursor;
}

void TextView::drag(const Pointer &at) {
    if (root() != nullptr) {
        move_to(spot_at(root()->type(), at.x, at.y), true);
    }
}

bool TextView::key(const Key &pressed) {
    if (pressed.ctrl && pressed.code == 'a') {
        select_all();

        return true;
    }

    if (pressed.ctrl && pressed.code == 'c') {
        if (const std::string taken = selection(); !taken.empty()) {
            Clipboard::write(taken);
        }

        return true;
    }

    // Taken so a selection never doubles as a press of whatever the app binds to them.
    return pressed.code == Code::Return || pressed.code == Code::Space;
}

void TextView::lost_focus() {
    Widget::lost_focus();

    clear_selection();
}

void TextView::paint(const Painter &painter) {
    if (_rich) {
        Spot from;
        Spot to;

        span(from, to);
        _rich->paint(painter, BLPoint{_box.x, _box.y}, from, to);

        return;
    }

    if (_rows.empty()) {
        return;
    }

    const BLFont &face = painter.font(_weight, _size);
    const double step = row_height(painter.type());
    // The ink of a row can reach into the rows next to it.
    const double bleed = Typeface::bleed(face);
    const BLRgba32 wash = Theme::alpha(Theme::palette().accent, 0.3);

    Spot from;
    Spot to;

    span(from, to);

    const bool marked = from != to;

    // Worked out from the clip rather than tested per row: a captured run holds
    // thousands of them and a repaint only ever shows a screenful.
    const BLRectI &clip = painter.clip();
    const double above = (clip.y - _box.y - bleed) / step;
    const double below = ((clip.y + clip.h) - _box.y + bleed) / step;

    const auto first = static_cast<size_t>(std::max(0.0, std::floor(above)));
    const auto last = std::min(_rows.size(), static_cast<size_t>(std::max(0.0, std::ceil(below))));

    for (size_t row = first; row < last; ++row) {
        const BLRect where{_box.x, _box.y + (static_cast<double>(row) * step), _box.w, step};

        const std::string &text = _rows[row];

        if (marked && row >= from.row && row <= to.row) {
            const size_t begins = row == from.row ? std::min(from.at, text.size()) : 0;
            const size_t ends = row == to.row ? std::min(to.at, text.size()) : text.size();

            // Measured and not kept: a row is drawn from glyphs, so nothing else
            // would ever ask for these prefixes again.
            const double left = painter.type().width_once(face, std::string_view(text).substr(0, begins));

            // A row selected through to its end is washed a little past its last
            // character, so a run of rows reads as one block.
            const double right = ends >= text.size() && row < to.row
                                         ? _box.w
                                         : painter.type().width_once(face, std::string_view(text).substr(0, ends));

            if (right > left) {
                painter.fill(BLRect{where.x + left, where.y, right - left, step}, wash);
            }
        }

        painter.row(face, where, text, _ink ? _ink(row) : Theme::palette().text);
    }
}
}
