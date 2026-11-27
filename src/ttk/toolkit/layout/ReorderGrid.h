// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_LAYOUT_REORDERGRID_H
#define TTK_LAYOUT_REORDERGRID_H


#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <blend2d/blend2d.h>

#include "ttk/draw/Theme.h"
#include "ttk/toolkit/Widget.h"

namespace ttk {
//! Geometry and drag state of a grid of equal cells whose order is changed by dragging one of them.
//!
//! The grid is not a widget. Its owner forwards the box from layout and the drag from the pointer, positions
//! its items with \ref cell_x(), \ref cell_y() and \ref slot(), and moves the dragged item from \ref origin()
//! to \ref target() when the drag lands. Indices start at 0 and fill the grid row by row.
//!
//! The items may also split into sections with \ref set_sections(). Each section starts on a new row under a
//! header strip that the owner paints, and a drag can carry an item into another section.
class ReorderGrid {
public:
    //! Spacing of a \ref ReorderGrid, in pixels.
    struct Metrics {
        //! Margin left and right of the cells inside the grid's box.
        double bleed = Theme::bleed;
        //! Gap between neighbouring cells, both across and down.
        double gutter = Theme::gutter;
        //! Space above the first row.
        double top = 0.0;
        //! Narrowest a cell may be. The grid has as many columns as fit at this width, and at least one.
        double narrowest = 0.0;
        //! Height of every row.
        double row_height = 0.0;
        //! Multiple the cell width is rounded down to. A coarser step gives fewer distinct cell widths while
        //! the grid is resized, which helps cells that cache a drawing per width.
        double step = 1.0;
        //! Height of the header strip above each section. Unused without sections.
        double header = 0.0;
    };

    //! One section given to \ref set_sections().
    struct Section {
        //! Number of cells in the section.
        int cells = 0;
        //! Folds the section to its header alone. Its cells are not shown and do not count in the indices.
        bool closed = false;
    };

    //! Creates a grid with `metrics` for the widget `page`, which is woken by \ref carried(). The grid does
    //! not own `page`.
    ReorderGrid(Widget *page, const Metrics &metrics) : _page(page), _metrics(metrics) {}

    //! Replaces all metrics with `metrics`. They take effect at the next \ref measure() or \ref place().
    void set_metrics(const Metrics &metrics) { _metrics = metrics; }

    //! Sets \ref Metrics::row_height to `height`.
    void set_row_height(const double height) {
        _metrics.row_height = height;

        lay_out();
    }

    //! Splits the items into consecutive `sections` and lays them out again. An empty `sections` removes the
    //! sections, and the grid is one run of cells again.
    //!
    //! An open section with no cells is its header alone. A drag over its header opens a cell for the item.
    //! A closed section is its header alone too, but a drag over it opens no cell and the layout does not
    //! grow. The dragged item leaves the shown cells instead. \ref target() is the last index, so every cell
    //! after \ref origin() closes up. The entry of \ref offsets() at \ref target() then belongs to the hidden
    //! item, and the owner ignores it.
    void set_sections(std::vector<Section> sections) {
        _given = std::move(sections);
        _spans.resize(_given.size());

        lay_out();
    }

    //! Computes \ref columns() and \ref cell() for a box `width` pixels wide, without changing the box.
    //!
    //! When `width` leaves less than \ref Metrics::narrowest between the margins, the grid has one column of
    //! that width and overflows the box.
    void measure(const double width) {
        const double room = std::max(_metrics.narrowest, width - (_metrics.bleed * 2.0));

        _columns = std::max(
                1, static_cast<int>(std::floor((room + _metrics.gutter) / (_metrics.narrowest + _metrics.gutter))));

        // Stepped: every distinct width is a card sprite and a shadow sprite built
        // from scratch, and a drag walks through one per frame. The row already ends
        // short of the header by up to a column's rounding.
        _cell = std::floor((room - ((_columns - 1) * _metrics.gutter)) / _columns / _metrics.step) * _metrics.step;

        lay_out();
    }

    //! Sets the box, in window coordinates, that every cell is positioned in and measures the grid for its
    //! width. During a drag, \ref target() becomes the cell under the pointer again, such as after a scroll.
    void place(const BLRect &box) {
        _box = box;

        measure(box.w);

        if (_dragging) {
            aim_at_pointer();
        }
    }

    //! Returns the number of columns as of the last \ref measure() or \ref place().
    [[nodiscard]] int columns() const { return _columns; }
    //! Returns the cell width in pixels as of the last \ref measure() or \ref place().
    [[nodiscard]] double cell() const { return _cell; }
    //! Returns \ref Metrics::row_height.
    [[nodiscard]] double row_height() const { return _metrics.row_height; }
    //! Returns \ref Metrics::gutter.
    [[nodiscard]] double gutter() const { return _metrics.gutter; }
    //! Returns \ref Metrics::top.
    [[nodiscard]] double top() const { return _metrics.top; }

    //! Returns the number of rows that `count` cells fill, 0 when `count` is 0.
    [[nodiscard]] int rows_for(const int count) const { return (count + _columns - 1) / _columns; }

    //! Returns the number of rows that `count` cells fill with one more tile after the last of them, such as a
    //! tile that adds an item. Returns 1 when `count` is 0.
    [[nodiscard]] int rows_with_adder(const int count) const { return (count / _columns) + 1; }

    //! Returns the box, in window coordinates, of the header strip of `section`. It spans the box given to
    //! \ref place() between the margins.
    [[nodiscard]] BLRect header(const int section) const {
        return {_box.x + _metrics.bleed,
                _box.y + _spans[static_cast<size_t>(section)].top,
                _box.w - (_metrics.bleed * 2.0),
                _metrics.header};
    }

    //! Returns the height of the sections from the top of the box, \ref Metrics::top included, down past the
    //! gutter of the last row. With `adder`, the last section holds one more tile after its cells, as
    //! \ref rows_with_adder() counts it. Returns \ref Metrics::top without sections.
    [[nodiscard]] double height(const bool adder) const {
        if (_spans.empty()) {
            return _metrics.top;
        }

        const Span &last = _spans.back();
        const int rows = adder ? rows_with_adder(last.count) : rows_for(last.count);

        return last.top + _metrics.header + (rows * (_metrics.row_height + _metrics.gutter));
    }

    //! Returns the left edge, in window coordinates, of the cell at `index` in the box given to \ref place().
    //!
    //! With sections, `index` counts the cells of all sections in order. The index one past the last cell is a
    //! trailing tile, and it belongs to the last section.
    [[nodiscard]] double cell_x(const int index) const {
        const int at = _spans.empty() ? index : index - span_at(index).start;

        return _box.x + _metrics.bleed + ((at % _columns) * (_cell + _metrics.gutter));
    }

    //! Returns the top edge, in window coordinates, of the cell at `index` in the box given to \ref place().
    [[nodiscard]] double cell_y(const int index) const {
        if (_spans.empty()) {
            const int row = index / _columns;

            return _box.y + _metrics.top + (row * (_metrics.row_height + _metrics.gutter));
        }

        const Span &span = span_at(index);
        const int row = (index - span.start) / _columns;

        return _box.y + span.top + _metrics.header + (row * (_metrics.row_height + _metrics.gutter));
    }

    //! Returns the cell that the item at `index` shows in while an item is being dragged.
    //!
    //! Items between \ref origin() and \ref target() shift one cell toward the origin to open a gap at the
    //! target. Returns `index` itself for every other item, for the dragged item, and when no drag is in
    //! progress.
    [[nodiscard]] int slot(const int index) const {
        if (_origin < 0 || index == _origin) {
            return index;
        }

        if (_origin < _target && index > _origin && index <= _target) {
            return index - 1;
        }

        if (_origin > _target && index >= _target && index < _origin) {
            return index + 1;
        }

        return index;
    }

    //! Tests whether a drag is in progress, from \ref grabbed() until \ref landed().
    [[nodiscard]] bool dragging() const { return _dragging; }
    //! Returns the index of the item being dragged, or -1 when no drag is in progress.
    [[nodiscard]] int origin() const { return _origin; }
    //! Returns the index the dragged item would take if dropped now, or -1 when no drag is in progress.
    //!
    //! With sections, a move to the next or previous section can keep the index, so the owner reads
    //! \ref target_section() too.
    [[nodiscard]] int target() const { return _target; }
    //! Returns the section the dragged item would land in, or -1 without sections or a drag.
    [[nodiscard]] int target_section() const { return _into; }
    //! Returns the place among the cells of \ref target_section() that the dragged item would take, or -1
    //! without sections or a drag. A drop at the end of a section gives the count of its cells without the
    //! dragged item. For a closed section that count is \ref Section::cells.
    [[nodiscard]] int target_place() const {
        if (_into < 0) {
            return -1;
        }

        const auto at = static_cast<size_t>(_into);

        return _given[at].closed ? _given[at].cells : _target - _spans[at].start;
    }

    //! Returns how far the dragged item has been carried across from its own cell, in pixels.
    //!
    //! The offset keeps the item under the pointer when \ref place() moves the box, such as in a scroll.
    [[nodiscard]] double carry_x() const { return _origin < 0 ? 0.0 : _pointerX - _grabX - cell_x(_origin); }
    //! Returns how far the dragged item has been carried down from its own cell, in pixels.
    [[nodiscard]] double carry_y() const { return _origin < 0 ? 0.0 : _pointerY - _grabY - cell_y(_origin); }

    //! Returns, for each index the items will hold once the drag lands, where the item moving to that index
    //! is drawn now, as an offset from that index's cell.
    //!
    //! `Card` must provide `slide_x()` and `slide_y()`, the offset an item is currently drawn at from its
    //! slot. Call it before \ref landed(), while \ref origin() and \ref target() still describe the drag.
    //! With sections, the offsets hold for the cells once the owner gives the sections their new counts.
    template <typename Card>
    [[nodiscard]] std::vector<BLPoint> offsets(const std::vector<Card *> &cards) const {
        std::vector<BLPoint> where(cards.size());

        for (int index = 0; std::cmp_less(index, cards.size()); ++index) {
            const int at = index == _origin ? _target : slot(index);

            if (at < 0 || std::cmp_greater_equal(at, cards.size())) {
                continue;
            }

            const Card *card = cards[static_cast<size_t>(index)];

            where[static_cast<size_t>(at)] = index == _origin
                    ? BLPoint{_pointerX - _grabX + card->slide_x() - cell_x(_target),
                              _pointerY - _grabY + card->slide_y() - cell_y(_target),}
                    : BLPoint{card->slide_x(), card->slide_y()};
        }

        return where;
    }

    //! Starts a drag of the item at `index`, held by the pointer at `[x, y]` in window coordinates.
    void grabbed(const int index, const double x, const double y) {
        _dragging = true;
        _origin = index;
        _target = index;
        _grabX = x - cell_x(index);
        _grabY = y - cell_y(index);

        if (!_spans.empty()) {
            _from = static_cast<int>(&span_at(index) - _spans.data());
            _into = _from;
        }

        _pointerX = x;
        _pointerY = y;
    }

    //! Moves the dragged item with the pointer at `[x, y]` and wakes the page.
    //!
    //! \ref target() becomes the cell under the pointer, clamped to the grid's columns and to the `count`
    //! items it holds. Must follow \ref grabbed().
    //!
    //! With sections, `count` is unused. The section under the pointer takes the item, at the end when the
    //! pointer is over its header. The grid lays the sections out as they will stand after the drop. A
    //! section that gains or loses a row moves every section below it, headers included. An owner that
    //! slides cells therefore remembers where they were drawn, not their slots.
    void carried(const int count, const double x, const double y) {
        _count = count;
        _pointerX = x;
        _pointerY = y;

        aim_at_pointer();
        _page->wake();
    }

    //! Ends the drag and clears \ref origin(), \ref target() and the carry offsets. Reorders nothing, so the
    //! owner reads both indices first.
    void landed() {
        _dragging = false;
        _origin = -1;
        _target = -1;
        _from = -1;
        _into = -1;

        lay_out();
    }

private:
    // A section as laid out now, with the dragged item counted where it would land.
    struct Span {
        int start = 0;
        int count = 0;
        double top = 0.0;
    };

    void lay_out() {
        const double step = _metrics.row_height + _metrics.gutter;

        double top = _metrics.top;
        int start = 0;

        for (size_t at = 0; at < _given.size(); ++at) {
            const Section &given = _given[at];
            const int count = given.closed ? 0
                                           : given.cells + (std::cmp_equal(at, _into) ? 1 : 0)
                                                     - (std::cmp_equal(at, _from) ? 1 : 0);

            _spans[at] = {.start = start, .count = count, .top = top};

            start += count;
            top += _metrics.header + (rows_for(count) * step);
        }
    }

    // The last span starting at or before `index`, which skips the empty ones.
    [[nodiscard]] const Span &span_at(const int index) const {
        return *(std::upper_bound(_spans.begin() + 1,
                                  _spans.end(),
                                  index,
                                  [](const int at, const Span &span) { return at < span.start; })
                 - 1);
    }

    [[nodiscard]] int section_under(const double down) const {
        return static_cast<int>(std::upper_bound(_spans.begin() + 1,
                                                 _spans.end(),
                                                 down,
                                                 [](const double at, const Span &span) { return at < span.top; })
                                - 1 - _spans.begin());
    }

    [[nodiscard]] int aim(const double x, const double y) {
        const double down = y - _box.y;

        // Moving the item to another section moves every header below it, so the search runs until it holds.
        for (int into = section_under(down); into != _into; into = section_under(down)) {
            _into = into;

            lay_out();
        }

        if (_given[static_cast<size_t>(_into)].closed) {
            return _spans.back().start + _spans.back().count;
        }

        const Span &span = _spans[static_cast<size_t>(_into)];
        const int last = span.count - 1;
        const double depth = down - span.top - _metrics.header;

        if (depth < 0.0) {
            return span.start + last;
        }

        const int row = static_cast<int>(std::floor(depth / (_metrics.row_height + _metrics.gutter)));

        return span.start + std::clamp((row * _columns) + column_at(x), 0, last);
    }

    void aim_at_pointer() {
        _target = _spans.empty() ? place_at(_count, _pointerX, _pointerY) : aim(_pointerX, _pointerY);
    }

    [[nodiscard]] int place_at(const int count, const double x, const double y) const {
        if (count == 0) {
            return 0;
        }

        const int row =
                static_cast<int>(std::floor((y - _box.y - _metrics.top) / (_metrics.row_height + _metrics.gutter)));

        return std::clamp((row * _columns) + column_at(x), 0, count - 1);
    }

    [[nodiscard]] int column_at(const double x) const {
        return std::clamp(static_cast<int>(std::floor((x - _box.x - _metrics.bleed) / (_cell + _metrics.gutter))),
                          0,
                          _columns - 1);
    }

    Widget *_page;

    Metrics _metrics;

    BLRect _box{};

    int _columns = 1;
    double _cell = 0.0;

    std::vector<Section> _given;
    std::vector<Span> _spans;

    int _origin = -1;
    int _target = -1;
    bool _dragging = false;

    int _from = -1;
    int _into = -1;

    double _grabX = 0.0;
    double _grabY = 0.0;

    double _pointerX = 0.0;
    double _pointerY = 0.0;
    int _count = 0;
};
}


#endif //TTK_LAYOUT_REORDERGRID_H
