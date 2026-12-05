// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <cstddef>
#include <vector>

#include <benchmark/benchmark.h>
#include <blend2d/blend2d.h>

#include "ttk/toolkit/Widget.h"
#include "ttk/toolkit/layout/ReorderGrid.h"

namespace {
// What offsets() reads off a card.
struct Card {
    double x = 0.0;
    double y = 0.0;

    [[nodiscard]] double slide_x() const { return x; }
    [[nodiscard]] double slide_y() const { return y; }
};

// The library shelf's width, with the first card in hand two cells to the right of
// its own: the neighbours between are shuffled, which is the drag's usual shape.
// With sections of 8 cells, the card is carried into the third section instead.
class Shelf {
public:
    explicit Shelf(const int count, const bool sectioned = false) : _cards(static_cast<size_t>(count)) {
        grid.place(BLRect{0.0, 0.0, 1180.0, 800.0});

        if (sectioned) {
            grid.set_sections(std::vector<ttk::ReorderGrid::Section>(static_cast<size_t>(std::max(1, count / 8)),
                                                                     {.cells = std::min(count, 8), .closed = false}));
        }

        for (Card &card : _cards) {
            held.push_back(&card);
        }

        const int to = sectioned && count > 16 ? 18 : 2;

        grid.grabbed(0, grid.cell_x(0) + 40.0, grid.cell_y(0) + 40.0);
        grid.carried(count, grid.cell_x(to) + 40.0, grid.cell_y(to) + 40.0);
    }

    ttk::Widget page;
    ttk::ReorderGrid grid{&page, {.top = 10.0, .narrowest = 244.0, .row_height = 232.0, .step = 8.0, .header = 36.0}};

    std::vector<Card *> held;

private:
    std::vector<Card> _cards;
};

// A resize hands the grid a new width every frame.
void ReorderGrid_measure(benchmark::State &state) {
    Shelf shelf(64);

    double width = 1180.0;
    double direction = -4.0;

    for ([[maybe_unused]] const auto step : state) {
        width += direction;

        if (width < 900.0 || width > 1400.0) {
            direction = -direction;
        }

        shelf.grid.measure(width);

        benchmark::DoNotOptimize(shelf.grid.cell());
    }
}

BENCHMARK(ReorderGrid_measure);

void ReorderGrid_measure_sections(benchmark::State &state) {
    Shelf shelf(static_cast<int>(state.range(0)), true);

    double width = 1180.0;
    double direction = -4.0;

    for ([[maybe_unused]] const auto step : state) {
        width += direction;

        if (width < 900.0 || width > 1400.0) {
            direction = -direction;
        }

        shelf.grid.measure(width);

        benchmark::DoNotOptimize(shelf.grid.cell());
    }
}

BENCHMARK(ReorderGrid_measure_sections)->Arg(64)->Arg(512);

// What the shelf's arrange reads per card per frame of a drag: the slot it shows
// in and where that cell is.
void ReorderGrid_cell_of(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));

    const Shelf shelf(count);

    for ([[maybe_unused]] const auto step : state) {
        for (int index = 0; index < count; ++index) {
            const int at = shelf.grid.slot(index);

            benchmark::DoNotOptimize(shelf.grid.cell_x(at));
            benchmark::DoNotOptimize(shelf.grid.cell_y(at));
        }
    }

    state.SetItemsProcessed(state.iterations() * count);
}

BENCHMARK(ReorderGrid_cell_of)->Arg(8)->Arg(64)->Arg(512);

void ReorderGrid_cell_of_sections(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));

    const Shelf shelf(count, true);

    for ([[maybe_unused]] const auto step : state) {
        for (int index = 0; index < count; ++index) {
            const int at = shelf.grid.slot(index);

            benchmark::DoNotOptimize(shelf.grid.cell_x(at));
            benchmark::DoNotOptimize(shelf.grid.cell_y(at));
        }
    }

    state.SetItemsProcessed(state.iterations() * count);
}

BENCHMARK(ReorderGrid_cell_of_sections)->Arg(8)->Arg(64)->Arg(512);

// One pointer report while a card is in hand: the target under it and the carry.
void ReorderGrid_carried(benchmark::State &state) {
    Shelf shelf(64);

    const double left = shelf.grid.cell_x(0);
    const double y = shelf.grid.cell_y(1) + 40.0;
    double x = left;

    for ([[maybe_unused]] const auto step : state) {
        x = x > left + 900.0 ? left : x + 14.0;

        shelf.grid.carried(64, x, y);

        benchmark::DoNotOptimize(shelf.grid.target());
    }
}

BENCHMARK(ReorderGrid_carried);

// Down the shelf and back, so the target section changes every few reports.
void ReorderGrid_carried_sections(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));

    Shelf shelf(count, true);

    const double x = shelf.grid.cell_x(1) + 40.0;
    const double bottom = shelf.grid.height(false);
    double y = 0.0;

    for ([[maybe_unused]] const auto step : state) {
        y = y > bottom ? 0.0 : y + 40.0;

        shelf.grid.carried(count, x, y);

        benchmark::DoNotOptimize(shelf.grid.target());
    }
}

BENCHMARK(ReorderGrid_carried_sections)->Arg(64)->Arg(512);

// The drop: where every card stands, by the index it is about to take.
void ReorderGrid_offsets(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));

    const Shelf shelf(count);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(shelf.grid.offsets(shelf.held));
    }

    state.SetItemsProcessed(state.iterations() * count);
}

BENCHMARK(ReorderGrid_offsets)->Arg(8)->Arg(64)->Arg(512);

void ReorderGrid_offsets_sections(benchmark::State &state) {
    const auto count = static_cast<int>(state.range(0));

    const Shelf shelf(count, true);

    for ([[maybe_unused]] const auto step : state) {
        benchmark::DoNotOptimize(shelf.grid.offsets(shelf.held));
    }

    state.SetItemsProcessed(state.iterations() * count);
}

BENCHMARK(ReorderGrid_offsets_sections)->Arg(8)->Arg(64)->Arg(512);
}
