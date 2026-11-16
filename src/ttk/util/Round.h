// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_UTIL_ROUND_H
#define TTK_UTIL_ROUND_H


namespace ttk {
//! Returns `value` rounded to the nearest integer, halves away from zero, as `std::lround` does.
//!
//! `std::lround` is a library call on x86-64 even when optimised, and the paint path rounds on every glyph and
//! colour. This compiles to a truncation and two compares. `value` must lie within the range of `long`.
[[nodiscard]] constexpr long rounded(const double value) {
    auto whole = static_cast<long>(value);
    const double rest = value - static_cast<double>(whole);

    if (rest >= 0.5) {
        ++whole;
    } else if (rest <= -0.5) {
        --whole;
    }

    return whole;
}
}


#endif //TTK_UTIL_ROUND_H
