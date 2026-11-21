// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <cctype>
#include <charconv>
#include <string>
#include <utility>
#include <vector>

#include <md4c.h>

extern "C" {
#include <entity.h>
}

#include "ttk/toolkit/Markdown.h"

namespace ttk::Markdown {
namespace {
using Tone = RichText::Tone;

constexpr std::string_view REPLACEMENT = "\xEF\xBF\xBD";

void utf8(std::string &out, const unsigned code) {
    if (code < 0x80U) {
        out += static_cast<char>(code);
    } else if (code < 0x800U) {
        out += static_cast<char>(0xC0U | (code >> 6U));
        out += static_cast<char>(0x80U | (code & 0x3FU));
    } else if (code < 0x10000U) {
        out += static_cast<char>(0xE0U | (code >> 12U));
        out += static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
        out += static_cast<char>(0x80U | (code & 0x3FU));
    } else {
        out += static_cast<char>(0xF0U | (code >> 18U));
        out += static_cast<char>(0x80U | ((code >> 12U) & 0x3FU));
        out += static_cast<char>(0x80U | ((code >> 6U) & 0x3FU));
        out += static_cast<char>(0x80U | (code & 0x3FU));
    }
}

// Turns `&amp;`, `&#38;` or `&#x26;` into the characters it names.
std::string decode(const std::string_view entity) {
    std::string out;

    if (entity.size() > 3 && entity[1] == '#') {
        const bool hex = entity[2] == 'x' || entity[2] == 'X';
        const char *digits = entity.data() + (hex ? 3 : 2);
        unsigned code = 0;

        const auto [_, failed] = std::from_chars(digits, entity.data() + entity.size() - 1, code, hex ? 16 : 10);

        if (failed != std::errc{} || code == 0 || code > 0x10FFFFU || (code >= 0xD800U && code <= 0xDFFFU)) {
            return std::string(REPLACEMENT);
        }

        utf8(out, code);
    } else if (const ENTITY *found = entity_lookup(entity.data(), entity.size()); found != nullptr) {
        utf8(out, found->codepoints[0]);

        if (found->codepoints[1] != 0) {
            utf8(out, found->codepoints[1]);
        }
    } else {
        out = entity;
    }

    return out;
}

std::string attribute(const MD_ATTRIBUTE &held) {
    std::string out;

    for (size_t at = 0; held.substr_offsets[at] < held.size; ++at) {
        const std::string_view part(held.text + held.substr_offsets[at],
                                    held.substr_offsets[at + 1] - held.substr_offsets[at]);

        switch (held.substr_types[at]) {
            case MD_TEXT_NULLCHAR:
                out += REPLACEMENT;
                break;
            case MD_TEXT_ENTITY:
                out += decode(part);
                break;
            default:
                out += part;
                break;
        }
    }

    return out;
}

// The anchor GitHub gives a heading: lower case, spaces as dashes, other punctuation dropped.
std::string slug(const std::string_view text) {
    std::string out;

    for (const char each : text) {
        const auto byte = static_cast<unsigned char>(each);

        if (byte >= 0x80U || std::isalnum(byte) != 0 || each == '-' || each == '_') {
            out += static_cast<char>(std::tolower(byte));
        } else if (each == ' ') {
            out += '-';
        }
    }

    return out;
}

bool line_break(std::string_view html) {
    std::string tag;

    for (const char each : html) {
        if (each != ' ' && each != '/') {
            tag += static_cast<char>(std::tolower(static_cast<unsigned char>(each)));
        }
    }

    return tag == "<br>";
}

// Turns md4c's events into blocks of rich text.
struct Reader {
    enum class Frame : std::uint8_t {
        Quote,
        Alert,
        Item,
    };

    struct List {
        bool ordered = false;
        bool tight = false;
        bool first = true;
        unsigned next = 1;
        char delimiter = '.';
    };

    RichText &out;

    std::vector<Frame> frames{};
    std::vector<List> lists{};
    std::vector<std::pair<RichText::Style, std::string>> spans{};
    std::vector<std::string> names{};

    // Whether a block takes text. Any block event closes it, since a block that holds text holds no other block.
    bool open = false;
    bool head = false;
    bool titling = false;

    RichText::Style style = RichText::Plain;
    std::string link{};
    std::string note{};
    std::string title{};
    size_t added = 0;
    size_t image = 0;

    // Quoted text is muted, while an alert keeps the colour of prose.
    [[nodiscard]] Tone tone() const { return std::ranges::contains(frames, Frame::Quote) ? Tone::Muted : Tone::Text; }

    [[nodiscard]] bool in_tight_item() const {
        return !lists.empty() && lists.back().tight && !frames.empty() && frames.back() == Frame::Item;
    }

    void add(const std::string_view text) {
        if (text.empty()) {
            return;
        }

        if (!open) {
            out.paragraph(tone());
            open = true;
        }

        if (link.empty()) {
            out.text(text, style);
        } else {
            out.link(text, link, style);
        }

        added += text.size();

        if (titling) {
            title += text;
        }
    }

    int enter(const MD_BLOCKTYPE type, void *detail) {
        open = false;

        switch (type) {
            case MD_BLOCK_QUOTE:
                frames.push_back(Frame::Quote);
                out.quote();
                break;
            case MD_BLOCK_ADMONITION: {
                std::string kind = attribute(static_cast<const MD_BLOCK_ADMONITION_DETAIL *>(detail)->type);
                const Tone colour = kind == "tip"       ? Tone::Success
                                    : kind == "warning" ? Tone::Warning
                                    : kind == "caution" ? Tone::Danger
                                                        : Tone::Accent;

                frames.push_back(Frame::Alert);
                out.quote(colour);
                out.paragraph(colour);
                kind[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(kind[0])));
                out.text(kind, RichText::Strong);
                break;
            }
            case MD_BLOCK_UL:
            case MD_BLOCK_OL: {
                if (in_tight_item()) {
                    out.tighten();
                }

                if (type == MD_BLOCK_UL) {
                    lists.push_back(List{.tight = static_cast<const MD_BLOCK_UL_DETAIL *>(detail)->is_tight != 0});
                } else {
                    const auto *list = static_cast<const MD_BLOCK_OL_DETAIL *>(detail);

                    lists.push_back(List{
                            .ordered = true,
                            .tight = list->is_tight != 0,
                            .next = list->start,
                            .delimiter = list->mark_delimiter,
                    });
                }

                break;
            }
            case MD_BLOCK_LI: {
                const auto *item = static_cast<const MD_BLOCK_LI_DETAIL *>(detail);
                List &list = lists.back();

                if (list.tight && !list.first) {
                    out.tighten();
                }

                if (item->is_task != 0) {
                    out.item(item->task_mark == ' ' ? RichText::Marker::Box : RichText::Marker::Ticked);
                } else if (list.ordered) {
                    out.item(std::to_string(list.next) + list.delimiter);
                } else {
                    out.item(lists.size() == 1   ? RichText::Marker::Disc
                             : lists.size() == 2 ? RichText::Marker::Ring
                                                 : RichText::Marker::Square);
                }

                list.first = false;
                ++list.next;
                frames.push_back(Frame::Item);
                break;
            }
            case MD_BLOCK_HR:
                out.rule();
                break;
            case MD_BLOCK_H: {
                const unsigned level = static_cast<const MD_BLOCK_H_DETAIL *>(detail)->level;

                out.heading(static_cast<int>(level), level == 6 ? Tone::Muted : tone());
                open = true;
                titling = true;
                title.clear();
                break;
            }
            case MD_BLOCK_CODE:
                out.code();
                open = true;
                break;
            case MD_BLOCK_P:
                out.paragraph(tone());
                open = true;

                // A footnote is named once its first paragraph exists.
                if (!note.empty()) {
                    out.anchor(std::exchange(note, {}));
                }

                break;
            case MD_BLOCK_TABLE:
                out.table(static_cast<const MD_BLOCK_TABLE_DETAIL *>(detail)->col_count);
                break;
            case MD_BLOCK_THEAD:
                head = true;
                break;
            case MD_BLOCK_TBODY:
                head = false;
                break;
            case MD_BLOCK_TH:
            case MD_BLOCK_TD: {
                const MD_ALIGN align = static_cast<const MD_BLOCK_TD_DETAIL *>(detail)->align;

                out.cell(align == MD_ALIGN_CENTER  ? Align::Centre
                         : align == MD_ALIGN_RIGHT ? Align::End
                                                   : Align::Start,
                         head);
                open = true;
                break;
            }
            case MD_BLOCK_FOOTNOTE_DEF_SECTION:
                out.rule();
                break;
            case MD_BLOCK_FOOTNOTE_DEF: {
                const std::string id = std::to_string(static_cast<const MD_BLOCK_FOOTNOTE_DEF_DETAIL *>(detail)->id);

                frames.push_back(Frame::Item);
                out.item(id + ".");
                note = "fn-" + id;
                break;
            }
            default:
                break;
        }

        return 0;
    }

    int leave(const MD_BLOCKTYPE type) {
        open = false;

        switch (type) {
            case MD_BLOCK_H: {
                const std::string name = slug(title);
                std::string unique = name;

                // A repeated heading takes the next free number, as GitHub numbers them.
                for (size_t count = 1; std::ranges::contains(names, unique); ++count) {
                    unique = name + "-" + std::to_string(count);
                }

                names.push_back(unique);
                out.anchor(unique);
                titling = false;
                break;
            }
            case MD_BLOCK_QUOTE:
            case MD_BLOCK_ADMONITION:
            case MD_BLOCK_LI:
            case MD_BLOCK_FOOTNOTE_DEF:
                frames.pop_back();
                out.close();
                break;
            case MD_BLOCK_UL:
            case MD_BLOCK_OL:
                lists.pop_back();
                break;
            default:
                break;
        }

        return 0;
    }

    int enter_span(const MD_SPANTYPE type, void *detail) {
        spans.emplace_back(style, link);

        switch (type) {
            case MD_SPAN_EM:
                style = style | RichText::Emphasis;
                break;
            case MD_SPAN_STRONG:
                style = style | RichText::Strong;
                break;
            case MD_SPAN_DEL:
                style = style | RichText::Struck;
                break;
            case MD_SPAN_CODE:
                style = style | RichText::Code;
                break;
            case MD_SPAN_A:
                link = attribute(static_cast<const MD_SPAN_A_DETAIL *>(detail)->href);
                break;
            case MD_SPAN_IMG:
                // A badge inside a link follows the link rather than its picture.
                if (link.empty()) {
                    link = attribute(static_cast<const MD_SPAN_IMG_DETAIL *>(detail)->src);
                }

                image = added;
                break;
            case MD_SPAN_FOOTNOTE_REF: {
                const std::string id = std::to_string(static_cast<const MD_SPAN_FOOTNOTE_REF_DETAIL *>(detail)->id);

                link = "#fn-" + id;
                add("[" + id + "]");
                break;
            }
            default:
                break;
        }

        return 0;
    }

    int leave_span(const MD_SPANTYPE type) {
        // An image has no picture here, so one without alternative text still shows a link to it.
        if (type == MD_SPAN_IMG && added == image) {
            add("image");
        }

        style = spans.back().first;
        link = std::move(spans.back().second);
        spans.pop_back();

        return 0;
    }

    int text(const MD_TEXTTYPE type, const std::string_view text) {
        switch (type) {
            case MD_TEXT_NULLCHAR:
                add(REPLACEMENT);
                break;
            case MD_TEXT_BR:
                add("\n");
                break;
            case MD_TEXT_SOFTBR:
                add(" ");
                break;
            case MD_TEXT_ENTITY:
                add(decode(text));
                break;
            case MD_TEXT_HTML:
                if (open && line_break(text)) {
                    add("\n");
                }

                break;
            default:
                add(text);
                break;
        }

        return 0;
    }
};
}

RichText parse(const std::string_view source) {
    RichText out;
    Reader reader{.out = out};
    MD_PARSER parser{};

    parser.flags = MD_DIALECT_GITHUB;
    parser.enter_block = [](const MD_BLOCKTYPE type, void *detail, void *self) {
        return static_cast<Reader *>(self)->enter(type, detail);
    };
    parser.leave_block = [](const MD_BLOCKTYPE type, void * /*detail*/, void *self) {
        return static_cast<Reader *>(self)->leave(type);
    };
    parser.enter_span = [](const MD_SPANTYPE type, void *detail, void *self) {
        return static_cast<Reader *>(self)->enter_span(type, detail);
    };
    parser.leave_span = [](const MD_SPANTYPE type, void * /*detail*/, void *self) {
        return static_cast<Reader *>(self)->leave_span(type);
    };
    parser.text = [](const MD_TEXTTYPE type, const MD_CHAR *text, const MD_SIZE size, void *self) {
        return static_cast<Reader *>(self)->text(type, std::string_view(text, size));
    };

    // md4c fails only when out of memory, and the text read until then is kept.
    md_parse(source.data(), static_cast<MD_SIZE>(source.size()), &parser, &reader);

    return out;
}
}
