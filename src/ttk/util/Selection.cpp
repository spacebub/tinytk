// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <utility>

#include "ttk/util/Selection.h"

namespace ttk {
void Selection::reset(const size_t rows) {
    _stamps.assign(rows, 0U);
    _era = 1;
    _baseCount = 0;
    _lo = -1;
    _hi = -1;
    _baseInRun = 0;
    _anchor = -1;
    _current = -1;
}

size_t Selection::count() const {
    return _baseCount + (_lo >= 0 ? static_cast<size_t>(_hi - _lo + 1) - _baseInRun : 0U);
}

bool Selection::click(const int row, const bool ctrl, const bool shift) {
    if (shift && ctrl && _anchor >= 0) {
        const size_t before = count();

        commit();
        run(_anchor, row);
        commit();

        return std::exchange(_current, row) != row || count() != before;
    }

    if (shift) {
        return extend(row);
    }

    if (!ctrl) {
        return alone(row);
    }

    commit();
    put(row, !in_base(row));
    _anchor = row;
    _current = row;

    return true;
}

bool Selection::alone(const int row) {
    if (row == _current && row == _anchor && count() == 1 && selected(row)) {
        return false;
    }

    clear_base();
    put(row, true);
    _anchor = row;
    _current = row;

    return true;
}

bool Selection::extend(const int to) {
    if (_anchor < 0) {
        return alone(to);
    }

    if (std::min(_anchor, to) == _lo && std::max(_anchor, to) == _hi && to == _current) {
        return false;
    }

    run(_anchor, to);
    _current = to;

    return true;
}

bool Selection::select_all() {
    if (_stamps.empty() || count() == _stamps.size()) {
        return false;
    }

    clear_base();
    _lo = 0;
    _hi = static_cast<int>(_stamps.size()) - 1;

    return true;
}

bool Selection::clear() {
    if (count() == 0) {
        return false;
    }

    clear_base();

    return true;
}

void Selection::set(const int row, const bool on) {
    // A row in the run stays selected until the run is folded into the base.
    if (!on && in_run(row)) {
        commit();
    }

    put(row, on);
}

size_t Selection::base_in(const int from, const int to) const {
    if (from > to || _baseCount == 0) {
        return 0;
    }

    size_t found = 0;

    for (int row = from; row <= to; ++row) {
        found += in_base(row) ? 1U : 0U;
    }

    return found;
}

void Selection::clear_base() {
    if (++_era == 0) {
        std::ranges::fill(_stamps, 0U);
        _era = 1;
    }

    _baseCount = 0;
    _lo = -1;
    _hi = -1;
    _baseInRun = 0;
}

void Selection::put(const int row, const bool on) {
    if (in_base(row) == on) {
        return;
    }

    _stamps[static_cast<size_t>(row)] = on ? _era : 0U;

    const size_t ranged = in_run(row) ? 1U : 0U;

    if (on) {
        ++_baseCount;
        _baseInRun += ranged;
    } else {
        --_baseCount;
        _baseInRun -= ranged;
    }
}

void Selection::run(const int from, const int to) {
    const int lo = std::min(from, to);
    const int hi = std::max(from, to);

    // Only the rows that enter or leave the run are counted, so moving its end by one costs one row.
    if (_lo < 0) {
        _baseInRun = base_in(lo, hi);
    } else {
        _baseInRun = _baseInRun - base_in(_lo, std::min(_hi, lo - 1)) - base_in(std::max(_lo, hi + 1), _hi)
                     + base_in(lo, std::min(hi, _lo - 1)) + base_in(std::max(lo, _hi + 1), hi);
    }

    _lo = lo;
    _hi = hi;
}

void Selection::commit() {
    if (_lo < 0) {
        return;
    }

    const int lo = std::exchange(_lo, -1);
    const int hi = std::exchange(_hi, -1);

    _baseInRun = 0;

    for (int row = lo; row <= hi; ++row) {
        put(row, true);
    }
}
}
