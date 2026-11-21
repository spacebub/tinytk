// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <array>
#include <fstream>
#include <map>
#include <utility>

#include "support/Fixtures.h"
#include "support/Sandbox.h"

namespace bench::Fixtures {
namespace {
constexpr std::array<const char *, 32> VOCABULARY = {
        "window", "surface", "damage", "frame",  "glyph", "label",   "button",  "field", "scroll", "panel", "shade",
        "accent", "border",  "margin", "column", "row",   "pointer", "focus",   "caret", "layer",  "popup", "dialog",
        "toast",  "hint",    "tween",  "clock",  "alarm", "thread",  "process", "fetch", "config", "path",
};

unsigned next(unsigned &state) {
    state = (state * 1103515245U) + 12345U;

    return (state >> 16U) & 0x7fffU;
}
}

std::string words(const int count, const unsigned seed) {
    unsigned state = seed;
    std::string out;

    for (int at = 0; at < count; ++at) {
        if (at > 0) {
            out.push_back(' ');
        }

        out += VOCABULARY[next(state) % VOCABULARY.size()];
    }

    return out;
}

std::string paragraph(const int sentences) {
    std::string out;

    for (int at = 0; at < sentences; ++at) {
        out += words(6 + (at % 7), static_cast<unsigned>(at) + 3U);
        out += ". ";
    }

    return out;
}

std::vector<std::string> lines(const int count) {
    std::vector<std::string> out;
    out.reserve(static_cast<size_t>(count));

    for (int at = 0; at < count; ++at) {
        out.push_back(std::to_string(at) + ": " + words(9, static_cast<unsigned>(at) + 1U));
    }

    return out;
}

std::string json(const int groups, const int items) {
    std::string out = "{\n  \"active\": \"group-0\",\n  \"groups\": [\n";

    for (int group = 0; group < groups; ++group) {
        out += "    {\"id\": \"group-" + std::to_string(group) + "\", \"name\": \""
               + words(3, static_cast<unsigned>(group) + 1U) + "\", \"items\": [\n";

        for (int item = 0; item < items; ++item) {
            out += "      {\"file\": \"/items/" + words(1, static_cast<unsigned>(item) + 7U) + std::to_string(item)
                   + ".dat\", \"index\": " + std::to_string(item)
                   + ", \"enabled\": " + (item % 3 == 0 ? "false" : "true") + "}" + (item + 1 < items ? ",\n" : "\n");
        }

        out += "    ]}" + std::string(group + 1 < groups ? ",\n" : "\n");
    }

    out += "  ]\n}\n";

    return out;
}

const std::filesystem::path &json_file(const int groups, const int items) {
    static std::map<std::pair<int, int>, std::filesystem::path> written;

    const auto key = std::make_pair(groups, items);

    if (const auto found = written.find(key); found != written.end()) {
        return found->second;
    }

    const std::filesystem::path at =
            Sandbox::root() / "fixtures" / ("groups-" + std::to_string(groups) + "-" + std::to_string(items) + ".json");

    std::error_code code;
    std::filesystem::create_directories(at.parent_path(), code);

    std::ofstream out(at, std::ios::binary);
    out << json(groups, items);

    return written.emplace(key, at).first->second;
}

std::string markdown(const int sections) {
    std::string out;

    for (int at = 0; at < sections; ++at) {
        const auto seed = static_cast<unsigned>(at) + 1U;
        const std::string number = std::to_string(at);

        out += "## Section " + number + " " + words(3, seed) + "\n\n";
        out += words(12, seed) + " **" + words(2, seed + 1U) + "** and *" + words(2, seed + 2U) + "* with `"
               + words(1, seed + 3U) + "` and a [link](https://example.com/" + number + "). " + paragraph(3) + "\n\n";

        for (int item = 0; item < 4; ++item) {
            out += "- " + words(5 + item, seed + static_cast<unsigned>(item)) + "\n";
        }

        out += "  - " + words(4, seed + 9U) + "\n\n```\n";

        for (int row = 0; row < 6; ++row) {
            out += "    " + words(4, seed + static_cast<unsigned>(row)) + "(" + number + ");\n";
        }

        out += "```\n\n| Name | Kind | Size |\n|:-----|:----:|-----:|\n";

        for (int row = 0; row < 4; ++row) {
            out += "| " + words(2, seed + static_cast<unsigned>(row)) + " | " + words(1, seed + 5U) + " | "
                   + std::to_string(row * 128) + " |\n";
        }

        out += "\n> " + paragraph(2) + "\n\n";
    }

    return out;
}

ttk::RichText rich(const int sections) {
    using ttk::RichText;
    RichText out;

    for (int at = 0; at < sections; ++at) {
        const auto seed = static_cast<unsigned>(at) + 1U;
        const std::string number = std::to_string(at);

        out.heading(2);
        out.text("Section " + number + " " + words(3, seed));
        out.paragraph();
        out.text(words(12, seed) + " ");
        out.text(words(2, seed + 1U), RichText::Strong);
        out.text(" and ");
        out.text(words(2, seed + 2U), RichText::Emphasis);
        out.text(" with ");
        out.text(words(1, seed + 3U), RichText::Code);
        out.text(" and a ");
        out.link("link", "https://example.com/" + number);
        out.text(". " + paragraph(3));

        for (int item = 0; item < 4; ++item) {
            if (item > 0) {
                out.tighten();
            }

            out.item(RichText::Marker::Disc);
            out.text(words(5 + item, seed + static_cast<unsigned>(item)));

            if (item < 3) {
                out.close();
            }
        }

        out.tighten();
        out.item(RichText::Marker::Ring);
        out.text(words(4, seed + 9U));
        out.close();
        out.close();
        out.code();

        for (int row = 0; row < 6; ++row) {
            out.text("    " + words(4, seed + static_cast<unsigned>(row)) + "(" + number + ");\n");
        }

        out.table(3);

        for (const ttk::Align align : {ttk::Align::Start, ttk::Align::Centre, ttk::Align::End}) {
            out.cell(align, true);
            out.text(align == ttk::Align::Start ? "Name" : align == ttk::Align::Centre ? "Kind" : "Size");
        }

        for (int row = 0; row < 4; ++row) {
            out.cell();
            out.text(words(2, seed + static_cast<unsigned>(row)));
            out.cell(ttk::Align::Centre);
            out.text(words(1, seed + 5U));
            out.cell(ttk::Align::End);
            out.text(std::to_string(row * 128));
        }

        out.quote();
        out.paragraph(RichText::Tone::Muted);
        out.text(paragraph(2));
        out.close();
    }

    return out;
}
}
