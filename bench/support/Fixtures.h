// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_BENCH_FIXTURES_H
#define TTK_BENCH_FIXTURES_H

#include <filesystem>
#include <string>
#include <vector>

#include "ttk/toolkit/RichText.h"

namespace bench::Fixtures {
// Deterministic, so a number means the same thing on the next commit.
std::string words(int count, unsigned seed = 1);
std::vector<std::string> lines(int count);
std::string paragraph(int sentences);

// An object holding `groups` groups of `items` entries each, as text and as a
// file in the sandbox.
std::string json(int groups, int items);
const std::filesystem::path &json_file(int groups, int items);

// A readme of `sections` sections, each a heading, a paragraph with styled words and a link, a compact list with a
// nested item, a code block, a table and a quote. The same document as Markdown source and as rich text.
std::string markdown(int sections);
ttk::RichText rich(int sections);
}

#endif //TTK_BENCH_FIXTURES_H
