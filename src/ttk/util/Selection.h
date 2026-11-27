// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_UTIL_SELECTION_H
#define TTK_UTIL_SELECTION_H


#include <cstddef>
#include <cstdint>
#include <vector>

namespace ttk {
//! Selected rows of a list, picked the way a file manager picks them.
//!
//! Rows are numbered from 0. Clearing and counting take the same time at any size, and moving the far end of a
//! Shift run costs only the rows that enter or leave it.
class Selection {
public:
    //! Lists `rows` rows with none selected, no anchor and no current row.
    void reset(size_t rows);

    //! Returns the number of rows.
    [[nodiscard]] size_t size() const { return _stamps.size(); }

    //! Tests whether `row` is selected.
    [[nodiscard]] bool selected(int row) const { return in_base(row) || in_run(row); }

    //! Returns the number of selected rows.
    [[nodiscard]] size_t count() const;

    //! Calls `visit` with each selected row, in order.
    template <typename Visit>
    void each(Visit &&visit) const {
        for (int row = 0, left = static_cast<int>(count()); left > 0; ++row) {
            if (selected(row)) {
                visit(row);
                --left;
            }
        }
    }

    //! Applies a click on `row`.
    //!
    //! A plain click selects the row alone. Ctrl toggles it and makes it the anchor. Shift selects the run from
    //! the anchor to the row on top of the rows selected before it, and the next Shift click moves that run.
    //! Ctrl+Shift selects the run for good. Shift without an anchor selects the row alone. The row becomes the current row. Returns whether the selection,
    //! the anchor or the current row changed.
    bool click(int row, bool ctrl, bool shift);

    //! Selects `row` alone and makes it the anchor and the current row. Returns whether anything changed.
    bool alone(int row);

    //! Selects the run from the anchor to `to` on top of the rows selected before it and makes `to` the current
    //! row, as Shift with an arrow key does. Selects `to` alone when there is no anchor. Returns whether anything
    //! changed.
    bool extend(int to);

    //! Selects every row and keeps the anchor and the current row. Returns whether anything changed.
    bool select_all();

    //! Unselects every row and keeps the anchor and the current row. Returns whether anything changed.
    bool clear();

    //! Selects or unselects `row`, leaves the other rows as they are and keeps the anchor and the current row,
    //! as when a list is shown again with the rows it had selected.
    void set(int row, bool on);

    //! Returns the row a Shift click runs from, or -1 when there is none.
    [[nodiscard]] int anchor() const { return _anchor; }

    //! Sets the row a Shift click runs from to `row`, or -1 for none.
    void set_anchor(const int row) { _anchor = row; }

    //! Returns the row last clicked or moved to, which may be unselected after a Ctrl click, or -1 when there
    //! is none.
    [[nodiscard]] int current() const { return _current; }

    //! Sets the current row to `row`, or -1 for none.
    void set_current(const int row) { _current = row; }

private:
    [[nodiscard]] bool in_base(const int row) const { return _stamps[static_cast<size_t>(row)] == _era; }
    [[nodiscard]] bool in_run(const int row) const { return _lo >= 0 && row >= _lo && row <= _hi; }
    [[nodiscard]] size_t base_in(int from, int to) const;

    void clear_base();
    void put(int row, bool on);
    void run(int from, int to);
    void commit();

    // A row is in the base when its stamp equals _era, so clearing every row is one increment.
    std::vector<std::uint32_t> _stamps;
    std::uint32_t _era = 1;
    size_t _baseCount = 0;
    // The rows from the anchor to the last Shift click, selected on top of the base while _lo is not -1.
    int _lo = -1;
    int _hi = -1;
    size_t _baseInRun = 0;
    int _anchor = -1;
    int _current = -1;
};
}


#endif //TTK_UTIL_SELECTION_H
