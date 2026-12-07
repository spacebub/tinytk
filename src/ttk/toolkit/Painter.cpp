// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "ttk/draw/Pixels.h"
#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Painter.h"
#include "ttk/util/Cache.h"
#include "ttk/util/Round.h"

namespace ttk {
namespace {

constexpr size_t KEPT = 256;

struct Folded {
    std::vector<Fold> lines;
    size_t used = 0;
};

Cache::RunMap<Folded> folds;
size_t asked = 0;

std::vector<Fold> fold_once(Typeface &type, const BLFont &font, std::string_view run, double room);

}

const std::vector<Fold> &fold_spans(Typeface &type, const BLFont &font, const std::string_view run, const double room) {
    auto [held, fresh] = Cache::run_entry(folds,
                                          Cache::RunView{
                                                  .font = reinterpret_cast<std::uintptr_t>(&font),
                                                  .at = rounded(room * 4.0),
                                                  .run = run,
                                          },
                                          KEPT);

    held.used = ++asked;

    if (fresh) {
        held.lines = fold_once(type, font, run, room);
    }

    return held.lines;
}

namespace {

std::vector<Fold> fold_once(Typeface &type, const BLFont &font, const std::string_view run, const double room) {
    std::vector<Fold> lines;
    std::string line;

    // The line's width, kept as the sum of its words: each word is shaped once,
    // where shaping the whole line per word was quadratic in its length.
    double used = 0.0;

    // Where the text held in `line` starts in `run`, and where it reaches to.
    size_t from = 0;
    size_t to = 0;

    const auto flush = [&] {
        lines.push_back(Fold{.text = line, .from = from, .to = to});
        line.clear();
        used = 0.0;
    };

    const double gap = type.width_word(font, " ");
    size_t at = 0;

    while (at <= run.size()) {
        const size_t space = run.find_first_of(" \n", at);
        const std::string_view word =
                run.substr(at, space == std::string_view::npos ? std::string_view::npos : space - at);
        const double wide = type.width_word(font, word);

        if (line.empty()) {
            from = at;
            line.assign(word);
            used = wide;
        } else if (used + gap + wide > room) {
            flush();
            from = at;
            line.assign(word);
            used = wide;
        } else {
            line += ' ';
            line += word;
            used += gap + wide;
        }

        // A single word wider than the line is cut at the last character that fits,
        // and never at less than one.
        while (used > room && line.size() > 1) {
            std::vector<size_t> cuts;

            for (size_t cut = 1; cut < line.size(); ++cut) {
                if ((static_cast<unsigned char>(line[cut]) & 0xc0U) != 0x80U) {
                    cuts.push_back(cut);
                }
            }

            if (cuts.empty()) {
                break;
            }

            size_t low = 0;
            size_t high = cuts.size();
            size_t fits = 0;

            while (low < high) {
                const size_t mid = low + ((high - low) / 2);

                if (type.width_once(font, std::string_view(line).substr(0, cuts[mid])) <= room) {
                    fits = mid + 1;
                    low = mid + 1;
                } else {
                    high = mid;
                }
            }

            const size_t cut = cuts[fits == 0 ? 0 : fits - 1];
            const std::string rest = line.substr(cut);

            line.resize(cut);
            to = from + cut;

            flush();

            from = to;
            line = rest;
            used = type.width_once(font, line);
        }

        to = at + word.size();

        if (space == std::string_view::npos) {
            break;
        }

        if (run[space] == '\n') {
            flush();
        }

        at = space + 1;
    }

    if (!line.empty() || lines.empty()) {
        lines.push_back(Fold{.text = line, .from = from, .to = to});
    }

    return lines;
}

}

double folded_width(Typeface &type, const BLFont &font, const std::string_view run) {
    const double gap = type.width_word(font, " ");
    double widest = 0.0;
    double line = 0.0;
    bool first = true;
    size_t at = 0;

    while (at <= run.size()) {
        const size_t end = run.find_first_of(" \n", at);
        const std::string_view word = run.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);

        line += (first ? 0.0 : gap) + type.width_word(font, word);
        first = false;
        widest = std::max(widest, line);

        if (end == std::string_view::npos) {
            break;
        }

        if (run[end] == '\n') {
            line = 0.0;
            first = true;
        }

        at = end + 1;
    }

    return widest;
}

double wrap_height(Typeface &type, const BLFont &font, const std::string_view run, const double room) {
    if (run.empty()) {
        return 0.0;
    }

    return static_cast<double>(fold_spans(type, font, run, room).size()) * type.line_height(font);
}

bool Painter::needed(const BLRect &box) const {
    if (box.w <= 0.0 || box.h <= 0.0) {
        return false;
    }

    if (box.x < _clip.x + _clip.w && box.x + box.w > _clip.x && box.y < _clip.y + _clip.h && box.y + box.h > _clip.y) {
        return true;
    }

    return _transformed;
}

void Painter::fill(const BLRect &box, const BLRgba32 tone) const {
    if (tone.a() == 0 || !needed(box)) {
        return;
    }

    const Pixels::Window pixels{*_context};

    _context->fill_rect(pixels.box(box), tone);
}

namespace {

// Blend2D's own cubic for a quarter circle, so a corner lands on the pixels its round rect would.
constexpr double KAPPA = 0.55228474983;

// The fewest rows of side worth filling as rectangles: a box off whole pixels pays more per rectangle.
constexpr double SIDE_ROWS = 12.0;
constexpr double SIDE_ROWS_OFF_PIXELS = 32.0;

struct Ring {
    double outer;
    double inner;
    double width;
};

// Adds the part of `ring` around `box` that lies within `depth` of the edge at `edge`, the top edge for a positive
// `sign` and the bottom one for a negative.
void add_band(
        BLPath &path, const BLRect &box, const double edge, const double sign, const double depth, const Ring &ring) {
    const double left = box.x;
    const double right = box.x + box.w;
    const double cut = edge + (sign * depth);
    const double bend = ring.outer * (1.0 - KAPPA);
    const double turn = ring.width + (ring.inner * (1.0 - KAPPA));
    const double inside = ring.width + ring.inner;
    const auto down = [&](const double by) { return edge + (sign * by); };

    path.move_to(left, cut);
    path.line_to(left, down(ring.outer));

    if (ring.outer > 0.0) {
        path.cubic_to(left, down(bend), left + bend, edge, left + ring.outer, edge);
    }

    path.line_to(right - ring.outer, edge);

    if (ring.outer > 0.0) {
        path.cubic_to(right - bend, edge, right, down(bend), right, down(ring.outer));
    }

    path.line_to(right, cut);
    path.line_to(right - ring.width, cut);
    path.line_to(right - ring.width, down(inside));

    if (ring.inner > 0.0) {
        path.cubic_to(right - ring.width, down(turn), right - turn, down(ring.width), right - inside, down(ring.width));
    }

    path.line_to(left + inside, down(ring.width));

    if (ring.inner > 0.0) {
        path.cubic_to(left + turn, down(ring.width), left + ring.width, down(turn), left + ring.width, down(inside));
    }

    path.line_to(left + ring.width, cut);
    path.close();
}

// Adds the part of a rounded rectangle filling `box` that lies within `depth` of the edge at `edge`, the top edge
// for a positive `sign` and the bottom one for a negative.
void add_cap(BLPath &path,
             const BLRect &box,
             const double edge,
             const double sign,
             const double depth,
             const double corner) {
    const double left = box.x;
    const double right = box.x + box.w;
    const double cut = edge + (sign * depth);
    const double bend = corner * (1.0 - KAPPA);
    const auto down = [&](const double by) { return edge + (sign * by); };

    path.move_to(left, cut);
    path.line_to(left, down(corner));
    path.cubic_to(left, down(bend), left + bend, edge, left + corner, edge);
    path.line_to(right - corner, edge);
    path.cubic_to(right - bend, edge, right, down(bend), right, down(corner));
    path.line_to(right, cut);
    path.close();
}

bool whole(const double at) {
    return at == std::floor(at);
}

// Whether a coordinate on a whole pixel stays on one in the image.
bool on_whole_pixels(const BLContext &context) {
    const BLMatrix2D &to = context.final_transform();

    return to.m00 == 1.0 && to.m11 == 1.0 && to.m01 == 0.0 && to.m10 == 0.0 && whole(to.m20) && whole(to.m21);
}

void fill_round(BLContext &context, BLPath &path, const BLRect &box, const double radius, const BLRgba32 tone) {
    const double corner = std::min(radius, std::min(box.w, box.h) / 2.0);

    if (corner <= 0.0) {
        context.fill_rect(box, tone);

        return;
    }

    // As outline() does: only the rows that bend are rasterised, and the middle meets them on whole pixels.
    const double top = std::ceil(box.y + corner);
    const double bottom = std::floor(box.y + box.h - corner);
    const bool aligned = whole(box.x) && whole(box.y) && whole(box.w) && whole(box.h);

    if (bottom - top < (aligned ? SIDE_ROWS : SIDE_ROWS_OFF_PIXELS) || !on_whole_pixels(context)) {
        context.fill_round_rect(box, corner, corner, tone);

        return;
    }

    path.clear();
    add_cap(path, box, box.y, 1.0, top - box.y, corner);
    add_cap(path, box, box.y + box.h, -1.0, box.y + box.h - bottom, corner);
    context.fill_path(path, tone);
    context.fill_rect(BLRect{box.x, top, box.w, bottom - top}, tone);
}

void draw_outline(BLContext &context,
                  BLPath &path,
                  const BLRect &box,
                  const double radius,
                  const double width,
                  const BLRgba32 tone) {
    const BLRect inset{box.x + (width / 2.0), box.y + (width / 2.0), box.w - width, box.h - width};
    const double corner = std::max(0.0, std::min(radius - (width / 2.0), std::min(inset.w, inset.h) / 2.0));

    // The ring between the outer and the inner rounded rectangle lands on the pixels a stroke would.
    const Ring ring{
            .outer = corner > 0.0 ? corner + (width / 2.0) : 0.0,
            .inner = corner > 0.0 ? std::max(0.0, corner - (width / 2.0)) : 0.0,
            .width = width,
    };

    // The sides are filled as rectangles, as rasterising a path costs by the row. They meet the bands on whole
    // pixels, since a pixel two fills share is blended twice.
    const double reach = std::max(ring.outer, width);
    const double top = std::ceil(box.y + reach);
    const double bottom = std::floor(box.y + box.h - reach);

    const bool aligned = whole(box.x) && whole(box.y) && whole(box.w) && whole(box.h) && whole(width);

    path.clear();

    if (bottom - top < (aligned ? SIDE_ROWS : SIDE_ROWS_OFF_PIXELS) || !on_whole_pixels(context)) {
        path.add_round_rect(BLRoundRect(box.x, box.y, box.w, box.h, ring.outer, ring.outer));
        path.add_round_rect(BLRoundRect(box.x + width,
                                        box.y + width,
                                        box.w - (width * 2.0),
                                        box.h - (width * 2.0),
                                        ring.inner,
                                        ring.inner),
                            BL_GEOMETRY_DIRECTION_CCW);
        context.fill_path(path, tone);

        return;
    }

    add_band(path, box, box.y, 1.0, top - box.y, ring);
    add_band(path, box, box.y + box.h, -1.0, box.y + box.h - bottom, ring);
    context.fill_path(path, tone);
    context.fill_rect(BLRect{box.x, top, width, bottom - top}, tone);
    context.fill_rect(BLRect{box.x + box.w - width, top, width, bottom - top}, tone);
}

}

void Painter::round(const BLRect &box, const double radius, const BLRgba32 tone) const {
    if (tone.a() == 0 || !needed(box)) {
        return;
    }

    // In window pixels, where the rows that bend can be told from the straight ones.
    const Pixels::Window pixels{*_context};

    fill_round(*_context, _ring, pixels.box(box), radius * pixels.factor(), tone);
}

void Painter::outline(const BLRect &box, const double radius, const double width, const BLRgba32 tone) const {
    if (box.w <= width * 2.0 || box.h <= width * 2.0 || width <= 0.0 || tone.a() == 0 || !needed(box)) {
        return;
    }

    const Pixels::Window pixels{*_context};
    const double line = pixels.line(width);
    const BLRect ring = pixels.box(box);

    if (ring.w > line * 2.0 && ring.h > line * 2.0) {
        draw_outline(*_context, _ring, ring, radius * pixels.factor(), line, tone);
    }
}

void Painter::circle(const BLPoint centre, const double radius, const BLRgba32 tone) const {
    if (radius > 0.0 && tone.a() != 0
        && needed(BLRect{centre.x - radius, centre.y - radius, radius * 2.0, radius * 2.0})) {
        _context->fill_circle(centre.x, centre.y, radius, tone);
    }
}

void Painter::path(const BLPath &shape, const BLRgba32 tone) const {
    if (tone.a() != 0) {
        _context->fill_path(shape, tone);
    }
}

void Painter::stroke(const BLPath &shape, const double width, const BLRgba32 tone) const {
    if (tone.a() == 0 || width <= 0.0) {
        return;
    }
    _context->set_stroke_width(width);
    _context->set_stroke_cap(BL_STROKE_CAP_POSITION_START, BL_STROKE_CAP_ROUND);
    _context->set_stroke_cap(BL_STROKE_CAP_POSITION_END, BL_STROKE_CAP_ROUND);
    _context->set_stroke_join(BL_STROKE_JOIN_ROUND);
    _context->stroke_path(shape, tone);
}

const BLFont &Painter::font(const int weight, const float size) const {
    return _type.at(weight, size);
}

double Painter::width(const BLFont &font, const std::string_view run) const {
    return _type.width(font, run);
}

double Painter::line_height(const BLFont &font) const {
    return _type.line_height(font);
}

const std::string &Painter::elide(const BLFont &font, const std::string_view run, const double room) const {
    return _type.elide(font, run, static_cast<float>(room));
}

void Painter::text(const BLFont &font, const BLPoint top, const std::string_view run, const BLRgba32 tone) const {
    _type.draw(*_context, font, top, run, tone);
}

double Painter::baseline(const BLFont &font, const BLRect &box) const {
    // On a whole pixel of the window, so what sits on it moves with a scroll by exactly the rows the scroll blits.
    return Pixels::nearest(box.y + (box.h / 2.0) + (static_cast<double>(_type.caps(font)) / 2.0));
}

void Painter::label(const BLFont &font,
                    const BLRect &box,
                    const Align align,
                    const std::string_view run,
                    const BLRgba32 tone) const {
    if (run.empty() || box.w <= 0.0) {
        return;
    }

    const std::string &shown = _type.elide(font, run, static_cast<float>(box.w));
    const double taken = align == Align::Start ? 0.0 : _type.width(font, shown);

    double x = box.x;

    if (align == Align::Centre) {
        x = box.x + ((box.w - taken) / 2.0);
    } else if (align == Align::End) {
        x = box.x + box.w - taken;
    }

    _type.draw_centred(*_context, font, BLPoint{x, box.y}, static_cast<float>(box.h), shown, tone);
}

void Painter::row(const BLFont &font, const BLRect &box, const std::string_view run, const BLRgba32 tone) const {
    row_on(font, BLPoint{box.x, baseline(font, box)}, box.w, run, tone);
}

void Painter::row(const BLFont &font,
                  const BLRect &box,
                  const std::string_view run,
                  const BLRgba32 tone,
                  const std::span<const Typeface::Band> bands) const {
    row_on(font, BLPoint{box.x, baseline(font, box)}, box.w, run, tone, bands);
}

void Painter::row_on(const BLFont &font,
                     const BLPoint start,
                     const double room,
                     const std::string_view run,
                     const BLRgba32 tone) const {
    if (run.empty() || room <= 0.0) {
        return;
    }

    _type.draw_once(*_context, font, BLPoint{start.x, start.y - font.metrics().ascent}, run, tone, room);
}

void Painter::row_on(const BLFont &font,
                     const BLPoint start,
                     const double room,
                     const std::string_view run,
                     const BLRgba32 tone,
                     const std::span<const Typeface::Band> bands) const {
    if (run.empty() || room <= 0.0) {
        return;
    }

    _type.draw_once(*_context, font, BLPoint{start.x, start.y - font.metrics().ascent}, run, tone, room, bands);
}

void Painter::tracked(const BLFont &font,
                      const BLPoint top,
                      const std::string_view run,
                      const BLRgba32 tone,
                      const double spacing) const {
    _type.draw_tracked(*_context, font, top, run, tone, static_cast<float>(spacing));
}

double
Painter::paragraph(const BLFont &font, const BLRect &box, const std::string_view run, const BLRgba32 tone) const {
    const double step = _type.line_height(font);
    const std::vector<Fold> &lines = fold_spans(_type, font, run, box.w);
    const double height = static_cast<double>(lines.size()) * step;

    if (tone.a() == 0) {
        return height;
    }

    size_t first = 0;
    size_t last = lines.size();

    if (step > 0.0 && !_transformed) {
        const double bleed = Typeface::bleed(font);
        const auto count = static_cast<double>(lines.size());

        first = static_cast<size_t>(std::clamp(std::floor((_clip.y - box.y - bleed) / step), 0.0, count));
        last = static_cast<size_t>(std::clamp(std::ceil((_clip.y + _clip.h - box.y + bleed) / step), 0.0, count));
    }

    for (size_t at = first; at < last; ++at) {
        _type.draw(*_context, font, BLPoint{box.x, box.y + (static_cast<double>(at) * step)}, lines[at].text, tone);
    }

    return height;
}

double Painter::wrap_height(const BLFont &font, const std::string_view run, const double room) const {
    return ttk::wrap_height(_type, font, run, room);
}

void Painter::push(const BLRect &box) const {
    _held.push_back(_clip);

    const int left = std::max(_clip.x, static_cast<int>(std::floor(box.x)));
    const int top = std::max(_clip.y, static_cast<int>(std::floor(box.y)));
    const int right = std::min(_clip.x + _clip.w, static_cast<int>(std::ceil(box.x + box.w)));
    const int bottom = std::min(_clip.y + _clip.h, static_cast<int>(std::ceil(box.y + box.h)));

    _clip = right > left && bottom > top ? BLRectI{left, top, right - left, bottom - top}
                                         : BLRectI{NOWHERE, NOWHERE, 0, 0};

    // Whole pixels, and the same ones `needed` answers for. A box off the grid,
    // which any odd window width gives, leaves a fractional clip that a blit of
    // a sprite through it lands skewed against.
    _context->save();

    // Scaled, the box alone goes to window pixels, as a whole repaint places it, and the context clip narrows it to
    // the damage. A sliver of the box cut by the damage first would snap by the rule for thin sides instead.
    if (const Pixels::Window pixels{*_context}) {
        const double x = std::floor(box.x);
        const double y = std::floor(box.y);

        _context->clip_to_rect(
                _clip.w > 0 ? pixels.box(BLRect{x, y, std::ceil(box.x + box.w) - x, std::ceil(box.y + box.h) - y})
                            : BLRect{});
    } else {
        _context->clip_to_rect(_clip);
    }
}

void Painter::pop() const {
    _context->restore();

    if (!_held.empty()) {
        _clip = _held.back();

        _held.pop_back();
    }
}
}
