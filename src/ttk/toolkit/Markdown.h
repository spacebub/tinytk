// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_TOOLKIT_MARKDOWN_H
#define TTK_TOOLKIT_MARKDOWN_H


#include <string_view>

#include "ttk/toolkit/RichText.h"

//! Markdown read with md4c, in the `ttk::markdown` target.
namespace ttk::Markdown {

//! Returns `source`, Markdown in the GitHub dialect, as rich text.
//!
//! Raw HTML is left out except for line breaks. An image shows as a link to it, with its alternative text. Alerts
//! are quotes with a coloured bar and a title. Footnotes are listed at the end. Headings are named as GitHub names
//! them, so a link to `#name` reaches them.
[[nodiscard]] RichText parse(std::string_view source);

}


#endif //TTK_TOOLKIT_MARKDOWN_H
