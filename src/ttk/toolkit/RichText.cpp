// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <optional>
#include <string>
#include <utility>

#include "ttk/draw/Theme.h"
#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Painter.h"
#include "ttk/toolkit/RichText.h"

namespace ttk {
namespace {
// Heading sizes over the size of prose, by level.
constexpr std::array<float, 7> SCALE{1.0F, 1.75F, 1.4F, 1.2F, 1.05F, 1.0F, 0.9F};

constexpr double PROSE_LEADING = 1.2;
constexpr double HEADING_LEADING = 1.15;
constexpr double CODE_LEADING = 1.2;

constexpr double QUOTE_BAR = 3.0;

constexpr std::array<std::string_view, 5> JOINTS{"", " ", "\n", "\n\n", "\t"};

size_t next_character(const std::string_view text, size_t at) {
    ++at;

    while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xc0U) == 0x80U) {
        ++at;
    }

    return at;
}
}

RichText::Leaf &RichText::start(const Leaf::Kind kind, const Gap gap) {
    Leaf &made = _leaves.emplace_back();

    made.kind = kind;
    made.gap = gap;
    made.frames = _open;
    _gap = Gap::Normal;
    _filling = kind != Leaf::Kind::Rule && kind != Leaf::Kind::Table;

    return made;
}

RichText::Inline &RichText::body() {
    Leaf &last = _leaves.back();

    return last.kind == Leaf::Kind::Table ? last.cells.back().body : last.body;
}

void RichText::open(Frame frame) {
    _filling = false;
    _open.push_back(static_cast<std::uint32_t>(_frames.size()));
    _frames.push_back(std::move(frame));
}

void RichText::paragraph(const Tone tone) {
    start(Leaf::Kind::Text, _gap).tone = tone;
}

void RichText::heading(const int level, const Tone tone) {
    Leaf &made = start(Leaf::Kind::Text, Gap::Large);

    made.level = static_cast<std::uint8_t>(std::clamp(level, 1, 6));
    made.tone = tone;
}

void RichText::code() {
    start(Leaf::Kind::Code, _gap);
}

void RichText::table(const size_t columns) {
    start(Leaf::Kind::Table, _gap).columns = std::max<size_t>(1, columns);
}

void RichText::cell(const Align align, const bool head) {
    _leaves.back().cells.push_back(Cell{.align = align, .head = head});
    _filling = true;
}

void RichText::rule() {
    start(Leaf::Kind::Rule, _gap);
}

void RichText::quote(const Tone bar) {
    open(Frame{.kind = Frame::Kind::Quote, .tone = bar});
}

void RichText::item(const Marker marker) {
    // In the order of Marker.
    static constexpr std::array<Deco::Kind, 5> MARKERS{
            Deco::Kind::Disc,
            Deco::Kind::Ring,
            Deco::Kind::Square,
            Deco::Kind::Box,
            Deco::Kind::Ticked,
    };

    open(Frame{.kind = Frame::Kind::Item, .marker = MARKERS[static_cast<size_t>(marker)]});
}

void RichText::item(std::string number) {
    open(Frame{.kind = Frame::Kind::Item, .marker = Deco::Kind::Number, .number = std::move(number)});
}

void RichText::close() {
    _filling = false;

    if (!_open.empty()) {
        _open.pop_back();
    }
}

void RichText::tighten() {
    _gap = Gap::Small;
}

void RichText::text(const std::string_view text, const Style style) {
    add(text, style, {});
}

void RichText::link(const std::string_view text, const std::string_view target, const Style style) {
    add(text, style, target);
}

void RichText::add(const std::string_view text, const Style style, const std::string_view target) {
    if (text.empty()) {
        return;
    }

    if (!_filling) {
        paragraph();
    }

    Inline &into = body();
    const auto from = static_cast<std::uint32_t>(into.text.size());
    std::int32_t linked = -1;

    if (!target.empty()) {
        if (_links.empty() || _links.back() != target) {
            _links.emplace_back(target);
        }

        linked = static_cast<std::int32_t>(_links.size() - 1);
    }

    // No face has a glyph for a tab.
    if (_leaves.back().kind == Leaf::Kind::Code && text.contains('\t')) {
        for (const char each : text) {
            into.text += each == '\t' ? std::string_view("    ") : std::string_view(&each, 1);
        }
    } else {
        into.text += text;
    }

    const auto to = static_cast<std::uint32_t>(into.text.size());

    if (!into.runs.empty() && into.runs.back().style == static_cast<std::uint8_t>(style)
        && into.runs.back().link == linked) {
        into.runs.back().to = to;
    } else {
        into.runs.push_back(Run{.from = from, .to = to, .style = static_cast<std::uint8_t>(style), .link = linked});
    }
}

void RichText::anchor(std::string name) {
    _anchors.emplace_back(std::move(name), _leaves.empty() ? 0 : _leaves.size() - 1);
}

BLRgba32 RichText::colour(const Tone tone) {
    const Theme::Palette &palette = Theme::palette();

    switch (tone) {
        case Tone::Text:
            return palette.text;
        case Tone::Muted:
            return palette.muted;
        case Tone::Accent:
            return palette.accent;
        case Tone::Border:
            return palette.border;
        case Tone::Success:
            return palette.success;
        case Tone::Warning:
            return palette.warning;
        case Tone::Danger:
            return palette.danger;
    }

    return palette.text;
}

int RichText::weight_of(const std::uint8_t style, const bool heading) const {
    const bool strong = (style & Strong) != 0;

    if ((style & Code) != 0) {
        return strong || heading ? Typeface::monoBold : Typeface::mono;
    }

    if (strong) {
        return Typeface::bold;
    }

    return heading ? _headingWeight : Typeface::regular;
}

float RichText::size_of(const std::uint8_t style, const float size) {
    return (style & Code) != 0 ? size * 0.9F : size;
}

RichText::Setting RichText::setting(Typeface &type, const BLFont &font, const float size, const double leading) {
    const double tall = type.line_height(font);
    const double step = std::round(tall * leading);

    return Setting{.size = size, .step = step, .base = std::round(((step - tall) / 2.0) + font.metrics().ascent)};
}

double RichText::code_pad() const {
    return std::round(0.3 * _size);
}

double RichText::fold(Typeface &type, const double width, const float size) {
    const int heading = Theme::palette().headingWeight >= Typeface::bold ? Typeface::bold : Typeface::semibold;

    if (width == _width && size == _size && heading == _headingWeight) {
        return _height;
    }

    _width = width;
    _size = size;
    _headingWeight = heading;
    _lines.clear();
    _decos.clear();

    for (Frame &frame : _frames) {
        frame.seen = false;
    }

    const double em = size;
    const std::array<double, 4> gaps{0.0, std::round(0.3 * em), std::round(0.9 * em), std::round(1.5 * em)};
    std::vector<std::uint32_t> fresh;
    double y = 0.0;

    for (size_t at = 0; at < _leaves.size(); ++at) {
        Leaf &leaf = _leaves[at];

        if (at > 0) {
            y += gaps[static_cast<size_t>(leaf.gap)];
        }

        leaf.top = y;
        fresh.clear();

        double x = 0.0;

        for (const std::uint32_t id : leaf.frames) {
            Frame &frame = _frames[id];

            if (!frame.seen) {
                frame.seen = true;
                frame.x = x;
                frame.top = y;
                fresh.push_back(id);
            }

            x += std::round(frame.kind == Frame::Kind::Quote ? QUOTE_BAR + (0.9 * em) : 1.8 * em);
        }

        const double room = std::max(em, width - x);
        const size_t first = _lines.size();
        const Joint joint = leaf.gap == Gap::Small ? Joint::Break : Joint::Para;

        switch (leaf.kind) {
            case Leaf::Kind::Text: {
                const bool titled = leaf.level > 0;
                const float sized = size * SCALE[std::min<size_t>(leaf.level, SCALE.size() - 1)];
                Setting set = setting(
                        type, type.at(weight_of(0, titled), sized), sized, titled ? HEADING_LEADING : PROSE_LEADING);

                set.x = x;
                set.room = room;
                set.heading = titled;
                set.tone = leaf.tone;

                flow(type, leaf.body, set, y, joint);

                if (leaf.level == 1 || leaf.level == 2) {
                    y += std::round(0.3 * em);
                    _decos.push_back(Deco{.box = BLRect{x, y, room, 1.0}});
                    y += 1.0;
                }

                break;
            }
            case Leaf::Kind::Code:
                lay_code(type, leaf, x, room, y, joint);
                break;
            case Leaf::Kind::Rule: {
                const double thick = std::max(2.0, std::round(0.2 * em));

                _decos.push_back(Deco{.box = BLRect{x, y, room, thick}});
                y += thick;

                break;
            }
            case Leaf::Kind::Table:
                lay_table(type, leaf, x, room, y, joint);
                break;
        }

        for (const std::uint32_t id : fresh) {
            if (_frames[id].kind == Frame::Kind::Item) {
                marker(type, _frames[id], first);
            }
        }

        for (const std::uint32_t id : leaf.frames) {
            _frames[id].bottom = y;
        }
    }

    for (const Frame &frame : _frames) {
        if (frame.kind == Frame::Kind::Quote && frame.seen) {
            _decos.push_back(Deco{
                    .tone = frame.tone,
                    .box = BLRect{frame.x, frame.top, QUOTE_BAR, frame.bottom - frame.top},
            });
        }
    }

    // In order down the document, so paint finds the ones under its clip without testing all of them.
    std::ranges::stable_sort(_decos, {}, [](const Deco &deco) { return deco.box.y; });
    _tallest = 0.0;

    for (const Deco &deco : _decos) {
        _tallest = std::max(_tallest, deco.box.h);
    }

    _height = y;

    return _height;
}

void RichText::flow(Typeface &type, const Inline &body, const Setting &set, double &y, const Joint joint) {
    const std::string_view text = body.text;
    const double pad = code_pad();

    Line line;
    double pen = 0.0;
    // Whether the next part may join the last piece, which a code span's padding prevents.
    bool joins = false;

    const auto open = [&](const Joint with) {
        line = Line{
                .x = set.x,
                .y = y,
                .w = set.room,
                .h = set.step,
                .base = set.base,
                .bandTop = y,
                .bandBottom = y + set.step,
                .tone = set.tone,
                .joint = with,
        };
        pen = 0.0;
        joins = false;
    };

    const auto close = [&] {
        if (set.align != Align::Start && pen < set.room) {
            const double shift = std::round((set.room - pen) * (set.align == Align::Centre ? 0.5 : 1.0));

            line.x += shift;
            line.w -= shift;
        }

        _lines.push_back(std::move(line));
        y += set.step;
    };

    // Words in a row mostly share a style, so the font of the last one saves a lookup.
    const BLFont *font = nullptr;
    std::uint8_t fontStyle = 0;

    const auto font_of = [&](const Run &run) -> const BLFont & {
        if (font == nullptr || run.style != fontStyle) {
            font = &type.at(weight_of(run.style, set.heading), size_of(run.style, set.size));
            fontStyle = run.style;
        }

        return *font;
    };

    const auto put =
            [&](const Run &run, const std::string_view part, const double wide, const bool lead, const bool tail) {
                const bool code = (run.style & Code) != 0;

                if (code && lead) {
                    pen += pad;
                    joins = false;
                }

                const auto from = static_cast<std::uint32_t>(line.text.size());
                const auto to = static_cast<std::uint32_t>(from + part.size());
                Piece *last = line.pieces.empty() ? nullptr : &line.pieces.back();

                if (joins && last->style == run.style && last->link == run.link) {
                    last->to = to;
                    last->w += static_cast<float>(wide);
                } else {
                    line.pieces.push_back(Piece{
                            .from = from,
                            .to = to,
                            .x = static_cast<float>(pen),
                            .w = static_cast<float>(wide),
                            .weight = weight_of(run.style, set.heading),
                            .size = size_of(run.style, set.size),
                            .style = run.style,
                            .link = run.link,
                    });
                }

                line.text += part;
                pen += wide;
                joins = !(code && tail);

                if (!joins) {
                    pen += pad;
                }
            };

    open(joint);

    size_t run = 0;
    size_t at = 0;
    bool spaced = false;
    size_t spaceRun = 0;
    // The width of each part of the word at hand, measured once to fit it and used again to place it.
    std::vector<double> widths;

    while (at < text.size()) {
        while (run + 1 < body.runs.size() && body.runs[run].to <= at) {
            ++run;
        }

        if (text[at] == '\n') {
            close();
            open(Joint::Break);
            spaced = false;
            ++at;

            continue;
        }

        if (text[at] == ' ') {
            if (!spaced) {
                spaced = true;
                spaceRun = run;
            }

            ++at;

            continue;
        }

        const size_t end = std::min(text.find_first_of(" \n", at), text.size());

        // A word can cross runs, as in **bold**plain, and is measured part by part.
        const auto parts = [&](auto &&each) {
            for (size_t index = run, from = at; from < end && index < body.runs.size(); ++index) {
                const Run &held = body.runs[index];
                const size_t to = std::min<size_t>(held.to, end);

                if (to > from) {
                    each(held, text.substr(from, to - from), from == held.from, to == held.to);
                }

                from = std::max(from, to);
            }
        };

        double wide = 0.0;

        widths.clear();
        parts([&](const Run &held, const std::string_view part, const bool lead, const bool tail) {
            const double edges = (held.style & Code) != 0 ? pad * ((lead ? 1.0 : 0.0) + (tail ? 1.0 : 0.0)) : 0.0;

            widths.push_back(type.width_word(font_of(held), part));
            wide += widths.back() + edges;
        });

        if (spaced && !line.text.empty()) {
            const Run &held = body.runs[spaceRun];
            const double space = type.width_word(font_of(held), " ");

            if (pen + space + wide > set.room) {
                close();
                open(Joint::Space);
            } else {
                put(held, " ", space, false, false);
            }
        }

        spaced = false;

        if (pen + wide <= set.room) {
            size_t index = 0;

            parts([&](const Run &held, const std::string_view part, const bool lead, const bool tail) {
                put(held, part, widths[index++], lead, tail);
            });
        } else {
            // A word wider than the line, such as a long link, is cut between characters.
            parts([&](const Run &held, const std::string_view part, const bool lead, const bool tail) {
                for (size_t from = 0; from < part.size();) {
                    const size_t to = next_character(part, from);
                    const std::string_view glyph = part.substr(from, to - from);
                    const double glyphWide = type.width_word(font_of(held), glyph);

                    if (!line.text.empty() && pen + glyphWide > set.room) {
                        close();
                        open(Joint::None);
                    }

                    put(held, glyph, glyphWide, lead && from == 0, tail && to == part.size());
                    from = to;
                }
            });
        }

        at = end;
    }

    close();
}

void RichText::lay_code(
        Typeface &type, const Leaf &leaf, const double x, const double room, double &y, const Joint joint) {
    const double pad = std::round(0.8 * _size);
    const float size = size_of(Code, _size);
    const BLFont &font = type.at(Typeface::mono, size);
    const Setting set = setting(type, font, size, CODE_LEADING);
    const double step = set.step;
    const double inner = std::max(1.0, room - (2.0 * pad));
    const double top = y;
    const size_t panel = _decos.size();

    _decos.push_back(Deco{.kind = Deco::Kind::Round, .box = BLRect{x, top, room, 0.0}});
    y += pad;

    const std::string_view text = leaf.body.text;
    Joint next = joint;

    for (size_t at = 0;;) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string_view rest = text.substr(at, end - at);

        // Code keeps its spacing, so a line too long for the panel is cut between characters.
        do {
            size_t cut = rest.size();
            const float whole = type.width_word(font, rest);

            if (whole > inner) {
                cut = type.nearest(font, rest, static_cast<float>(inner));

                while (cut > 0 && type.width_once(font, rest.substr(0, cut)) > inner) {
                    do {
                        --cut;
                    } while (cut > 0 && (static_cast<unsigned char>(rest[cut]) & 0xc0U) == 0x80U);
                }

                cut = cut == 0 ? next_character(rest, 0) : cut;
            }

            const auto shown = static_cast<std::uint32_t>(cut);

            _lines.push_back(Line{
                    .text = std::string(rest.substr(0, cut)),
                    .pieces =
                            {
                                    Piece{
                                            .to = shown,
                                            .w = cut == rest.size() ? whole
                                                                    : type.width_word(font, rest.substr(0, cut)),
                                            .weight = Typeface::mono,
                                            .size = size,
                                    },
                            },
                    .x = x + pad,
                    .y = y,
                    .w = inner,
                    .h = step,
                    .base = set.base,
                    .bandTop = y,
                    .bandBottom = y + step,
                    .joint = next,
            });

            next = Joint::None;
            y += step;
            rest.remove_prefix(cut);
        } while (!rest.empty());

        // A newline at the very end closes the last line rather than opening an empty one.
        if (end + 1 >= text.size()) {
            break;
        }

        next = Joint::Break;
        at = end + 1;
    }

    y += pad;
    _decos[panel].box.h = y - top;
}

double RichText::natural(Typeface &type, const Inline &body, const Setting &set) {
    const size_t first = _lines.size();
    Setting wide = set;
    double y = 0.0;

    wide.room = std::numeric_limits<double>::max();
    wide.align = Align::Start;

    flow(type, body, wide, y, Joint::None);

    double widest = 0.0;

    for (size_t at = first; at < _lines.size(); ++at) {
        if (!_lines[at].pieces.empty()) {
            const Piece &last = _lines[at].pieces.back();

            widest = std::max(widest, last.x + last.w + ((last.style & Code) != 0 ? code_pad() : 0.0));
        }
    }

    _lines.resize(first);

    return widest;
}

void RichText::lay_table(
        Typeface &type, const Leaf &leaf, const double x, const double room, double &y, const Joint joint) {
    const size_t columns = leaf.columns;
    // A row built short of cells ends in empty ones.
    const size_t rows = (leaf.cells.size() + columns - 1) / columns;
    const Cell blank{};
    const auto cell_at = [&](const size_t index) -> const Cell & {
        return index < leaf.cells.size() ? leaf.cells[index] : blank;
    };

    const double padX = std::round(0.6 * _size);
    const double padY = std::round(0.35 * _size);
    const double narrowest = (2.0 * padX) + _size;

    const auto setting_of = [&](const Cell &cell) {
        Setting set = setting(type, type.at(weight_of(0, cell.head), _size), _size, PROSE_LEADING);

        set.heading = cell.head;
        set.align = cell.align;

        return set;
    };

    std::vector<double> widths(columns, narrowest);

    for (size_t at = 0; at < rows * columns; ++at) {
        const Cell &cell = cell_at(at);

        widths[at % columns] =
                std::max(widths[at % columns], natural(type, cell.body, setting_of(cell)) + (2.0 * padX));
    }

    // Columns narrower than a fair share keep their width, and the others split what is left by theirs.
    if (std::accumulate(widths.begin(), widths.end(), 0.0) > room) {
        std::vector<bool> kept(columns, false);
        double left = room;
        size_t open = columns;

        for (bool settled = false; !settled && open > 0;) {
            settled = true;

            for (size_t column = 0; column < columns; ++column) {
                if (!kept[column] && widths[column] <= left / static_cast<double>(open)) {
                    kept[column] = true;
                    left -= widths[column];
                    --open;
                    settled = false;
                }
            }
        }

        double wanted = 0.0;

        for (size_t column = 0; column < columns; ++column) {
            wanted += kept[column] ? 0.0 : widths[column];
        }

        for (size_t column = 0; column < columns; ++column) {
            if (!kept[column]) {
                widths[column] = std::max(narrowest, std::floor(left * widths[column] / wanted));
            }
        }
    }

    const double across = std::accumulate(widths.begin(), widths.end(), 0.0);
    const double top = y;

    for (size_t row = 0; row < rows; ++row) {
        const size_t first = _lines.size();
        const double rowTop = y;
        double rowBottom = y;
        double left = x;

        for (size_t column = 0; column < columns; ++column) {
            const Cell &cell = cell_at((row * columns) + column);
            Setting set = setting_of(cell);
            double cellY = rowTop + padY;

            set.x = left + padX;
            set.room = std::max(1.0, widths[column] - (2.0 * padX));

            flow(type, cell.body, set, cellY, column > 0 ? Joint::Tab : row > 0 ? Joint::Break : joint);

            rowBottom = std::max(rowBottom, cellY + padY);
            left += widths[column];
        }

        for (size_t at = first; at < _lines.size(); ++at) {
            _lines[at].bandTop = rowTop;
            _lines[at].bandBottom = rowBottom;
        }

        if (row > 0) {
            _decos.push_back(Deco{.box = BLRect{x, rowTop, across, 1.0}});
        }

        y = rowBottom;
    }

    double edge = x;

    for (const double wide : widths) {
        _decos.push_back(Deco{.box = BLRect{edge, top, 1.0, y - top}});
        edge += wide;
    }

    _decos.push_back(Deco{.box = BLRect{edge - 1.0, top, 1.0, y - top}});
    _decos.push_back(Deco{.box = BLRect{x, top, across, 1.0}});
    _decos.push_back(Deco{.box = BLRect{x, y - 1.0, across, 1.0}});
}

void RichText::marker(Typeface &type, const Frame &frame, const size_t first) {
    const BLFont &font = type.at(Typeface::regular, _size);
    const double baseline = first < _lines.size() ? _lines[first].y + _lines[first].base : frame.top + _size;
    const double middle = baseline - (type.caps(font) * 0.5);
    const double right = frame.x + std::round(1.8 * _size) - std::round(0.45 * _size);

    switch (frame.marker) {
        case Deco::Kind::Disc:
        case Deco::Kind::Ring:
        case Deco::Kind::Square: {
            const double radius = std::max(2.0, 0.17 * _size);

            _decos.push_back(Deco{
                    .kind = frame.marker,
                    .tone = Tone::Text,
                    .box = BLRect{right - (2.0 * radius), middle - radius, 2.0 * radius, 2.0 * radius},
            });

            break;
        }
        case Deco::Kind::Box:
        case Deco::Kind::Ticked: {
            const double side = std::round(0.95 * _size);
            const bool ticked = frame.marker == Deco::Kind::Ticked;

            _decos.push_back(Deco{
                    .kind = frame.marker,
                    .tone = ticked ? Tone::Accent : Tone::Muted,
                    .box = BLRect{right - side, std::round(middle - (side / 2.0)), side, side},
            });

            break;
        }
        case Deco::Kind::Number: {
            const double wide = type.width(font, frame.number);

            _decos.push_back(Deco{
                    .kind = Deco::Kind::Number,
                    .tone = Tone::Text,
                    .box = BLRect{right - wide, baseline, wide, 0.0},
                    .label = frame.number,
            });

            break;
        }
        default:
            break;
    }
}

void RichText::paint(const Painter &painter, const BLPoint origin, const Spot from, const Spot to) const {
    Typeface &type = painter.type();
    const Theme::Palette &palette = Theme::palette();

    const BLRectI &clip = painter.clip();
    const double above = clip.y - origin.y;
    const double below = clip.y + clip.h - origin.y;
    // A number sits on its baseline with no height of its own, so the search reaches a size of prose further.
    const auto first = std::ranges::partition_point(
            _decos, [&](const Deco &deco) { return deco.box.y < above - _tallest - _size; });

    for (auto at = first; at != _decos.end() && at->box.y < below + _size; ++at) {
        const Deco &deco = *at;
        const BLRect box{origin.x + deco.box.x, origin.y + deco.box.y, deco.box.w, deco.box.h};

        if (!painter.needed(BLRect{box.x, box.y - _size, box.w + 1.0, box.h + (2.0 * _size)})) {
            continue;
        }

        const BLRgba32 tone = colour(deco.tone);
        const BLPoint centre{box.x + (box.w / 2.0), box.y + (box.h / 2.0)};

        switch (deco.kind) {
            case Deco::Kind::Fill:
            case Deco::Kind::Square:
                painter.fill(box, tone);
                break;
            case Deco::Kind::Round:
                painter.round(box, Theme::radiusSmall * 0.75, Theme::alpha(palette.text, 0.08));
                break;
            case Deco::Kind::Disc:
                painter.circle(centre, box.w / 2.0, tone);
                break;
            case Deco::Kind::Ring:
                painter.outline(box, box.w / 2.0, 1.2, tone);
                break;
            case Deco::Kind::Box:
                painter.outline(box, 3.0, 1.5, tone);
                break;
            case Deco::Kind::Ticked: {
                BLPath tick;

                tick.move_to(box.x + (box.w * 0.26), box.y + (box.h * 0.52));
                tick.line_to(box.x + (box.w * 0.43), box.y + (box.h * 0.69));
                tick.line_to(box.x + (box.w * 0.75), box.y + (box.h * 0.33));

                painter.round(box, 3.0, tone);
                painter.stroke(tick, 1.6, palette.accentText);

                break;
            }
            case Deco::Kind::Number:
                painter.row_on(
                        painter.font(Typeface::regular, _size), BLPoint{box.x, box.y}, box.w + _size, deco.label, tone);
                break;
        }
    }

    const BLRgba32 wash = Theme::alpha(palette.accent, 0.3);
    const BLRgba32 tint = Theme::alpha(palette.text, 0.08);
    const double pad = code_pad();
    const bool marked = from != to;

    const auto start = std::ranges::partition_point(_lines, [&](const Line &line) { return line.bandBottom <= above; });

    for (auto at = start; at != _lines.end() && at->bandTop < below; ++at) {
        const Line &line = *at;
        const auto row = static_cast<size_t>(at - _lines.begin());
        const double left = origin.x + line.x;
        const double top = origin.y + line.y;
        const double baseline = top + line.base;

        for (const Piece &piece : line.pieces) {
            if ((piece.style & Code) != 0) {
                const BLFont &font = painter.font(piece.weight, piece.size);
                const double high = std::round(baseline - font.metrics().ascent) - 1.0;
                // A span wrapped onto a new line has no padding reserved at its start, so the pill stays in the line.
                const double begin = std::max(0.0, piece.x - pad);
                const double end = std::min(line.w, piece.x + piece.w + pad);

                painter.round(BLRect{left + begin, high, end - begin, type.line_height(font) + 2.0}, 3.0, tint);
            }
        }

        if (marked && row >= from.row && row <= to.row) {
            const size_t begins = row == from.row ? std::min(from.at, line.text.size()) : 0;
            const size_t ends = row == to.row ? std::min(to.at, line.text.size()) : line.text.size();

            const auto x_of = [&](const size_t offset) -> double {
                for (const Piece &piece : line.pieces) {
                    if (offset <= piece.to) {
                        const size_t into = offset > piece.from ? offset - piece.from : 0;
                        const BLFont &font = painter.font(piece.weight, piece.size);

                        return piece.x + type.width_once(font, std::string_view(line.text).substr(piece.from, into));
                    }
                }

                return line.pieces.empty() ? 0.0 : static_cast<double>(line.pieces.back().x + line.pieces.back().w);
            };

            const double begin = x_of(begins);
            const double end = ends >= line.text.size() && row < to.row ? line.w : x_of(ends);

            if (end > begin) {
                painter.fill(BLRect{left + begin, top, end - begin, line.h}, wash);
            }
        }

        for (const Piece &piece : line.pieces) {
            const BLFont &font = painter.font(piece.weight, piece.size);
            const std::string_view run = std::string_view(line.text).substr(piece.from, piece.to - piece.from);
            const BLRgba32 tone = piece.link >= 0 ? palette.accent : colour(line.tone);
            const double x = left + piece.x;
            // A piece is measured word by word and shaped whole, so it gets slack before the ellipsis would cut it.
            const double room = piece.w + _size;

            // There is no italic face, so emphasis leans the regular one.
            if ((piece.style & Emphasis) != 0) {
                BLContext &context = painter.context();

                context.save();
                context.translate(x, baseline);
                context.skew(-0.2, 0.0);
                painter.row_on(font, BLPoint{0.0, 0.0}, room, run, tone);
                context.restore();
            } else {
                painter.row_on(font, BLPoint{x, baseline}, room, run, tone);
            }

            if ((piece.style & Struck) != 0) {
                const double thick = std::max(1.0, std::round(piece.size / 14.0));

                painter.fill(BLRect{x, std::round(baseline - (type.caps(font) * 0.4)), piece.w, thick}, tone);
            }
        }
    }
}

size_t RichText::line_at(const double x, const double y) const {
    auto at = std::ranges::partition_point(_lines, [y](const Line &line) { return line.bandBottom <= y; });

    // Between two bands the nearer one wins.
    if (at == _lines.end()
        || (at != _lines.begin() && y < at->bandTop && y - std::prev(at)->bandBottom < at->bandTop - y)) {
        --at;
    }

    // The cells of one table row share a band, and the nearest line in it wins.
    const double band = at->bandTop;

    while (at != _lines.begin() && std::prev(at)->bandTop == band) {
        --at;
    }

    size_t best = static_cast<size_t>(at - _lines.begin());
    double nearest = std::numeric_limits<double>::max();

    for (; at != _lines.end() && at->bandTop == band; ++at) {
        const double dy = std::max({0.0, at->y - y, y - (at->y + at->h)});
        const double dx = std::max({0.0, at->x - x, x - (at->x + at->w)});

        if ((dx * dx) + (dy * dy) < nearest) {
            nearest = (dx * dx) + (dy * dy);
            best = static_cast<size_t>(at - _lines.begin());
        }
    }

    return best;
}

RichText::Spot RichText::spot_at(Typeface &type, const double x, const double y) const {
    if (_lines.empty()) {
        return {};
    }

    const size_t row = line_at(x, y);
    const Line &line = _lines[row];
    const double into = x - line.x;

    for (const Piece &piece : line.pieces) {
        if (into < piece.x + piece.w) {
            if (into <= piece.x) {
                return Spot{.row = row, .at = piece.from};
            }

            const std::string_view run = std::string_view(line.text).substr(piece.from, piece.to - piece.from);

            return Spot{
                    .row = row,
                    .at = piece.from
                          + type.nearest(type.at(piece.weight, piece.size), run, static_cast<float>(into - piece.x)),
            };
        }
    }

    return Spot{.row = row, .at = line.text.size()};
}

std::string RichText::copy(const Spot from, const Spot to) const {
    std::string out;

    for (size_t row = from.row; row <= to.row && row < _lines.size(); ++row) {
        const std::string &text = _lines[row].text;
        const size_t begins = row == from.row ? std::min(from.at, text.size()) : 0;
        const size_t ends = row == to.row ? std::min(to.at, text.size()) : text.size();

        if (row != from.row) {
            out += JOINTS[static_cast<size_t>(_lines[row].joint)];
        }

        if (ends > begins) {
            out.append(text, begins, ends - begins);
        }
    }

    return out;
}

RichText::Spot RichText::end() const {
    return _lines.empty() ? Spot{} : Spot{.row = _lines.size() - 1, .at = _lines.back().text.size()};
}

const std::string *RichText::link_at(const double x, const double y) const {
    if (_lines.empty()) {
        return nullptr;
    }

    const Line &line = _lines[line_at(x, y)];
    const double into = x - line.x;

    if (y < line.y || y >= line.y + line.h) {
        return nullptr;
    }

    for (const Piece &piece : line.pieces) {
        if (piece.link >= 0 && into >= piece.x && into < piece.x + piece.w) {
            return &_links[static_cast<size_t>(piece.link)];
        }
    }

    return nullptr;
}

std::optional<double> RichText::target(const std::string_view name) const {
    for (const auto &[slug, leaf] : _anchors) {
        if (slug == name && leaf < _leaves.size()) {
            return _leaves[leaf].top;
        }
    }

    return std::nullopt;
}
}
