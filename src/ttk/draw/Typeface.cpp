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
#include <cstring>
#include <limits>
#include <string>
#include <system_error>
#include <unordered_set>

#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#define TTK_MERGE_SSE2
#endif

#include "ttk/draw/Pixels.h"
#include "ttk/draw/Typeface.h"
#include "ttk/system/Env.h"
#include "ttk/system/Paths.h"
#include "ttk/util/Cache.h"
#include "ttk/util/Round.h"

namespace ttk {
namespace {

// Candidate faces per weight, in order of preference. The first that loads wins.
// Blend2D reads a file and offers no enumeration. A bare name is looked for under the font
// directories: distributions agree on what the files are called and not on where they sit.
struct Face {
    int weight;
    const char *file;
};

const Face FACES[] = {
#ifdef _WIN32
        {Typeface::regular, "C:/Windows/Fonts/segoeui.ttf"},
        {Typeface::semibold, "C:/Windows/Fonts/seguisb.ttf"},
        {Typeface::bold, "C:/Windows/Fonts/segoeuib.ttf"},
        {Typeface::mono, "C:/Windows/Fonts/consola.ttf"},
        {Typeface::monoBold, "C:/Windows/Fonts/consolab.ttf"},
#elifdef __APPLE__
        {Typeface::regular, "/System/Library/Fonts/SFNS.ttf"},
        {Typeface::regular, "/System/Library/Fonts/Helvetica.ttc"},
        {Typeface::bold, "/System/Library/Fonts/SFNS.ttf"},
        {Typeface::mono, "/System/Library/Fonts/Menlo.ttc"},
        {Typeface::mono, "/System/Library/Fonts/Monaco.ttf"},
#else
        // Blend2D draws a variable font at its default weight, so the Adwaita Sans and [wght]
        // files stand in for a bold only where no bold file exists.
        {.weight = Typeface::regular, .file = "NotoSans-Regular.ttf"},
        {.weight = Typeface::regular, .file = "Cantarell-Regular.otf"},
        {.weight = Typeface::regular, .file = "DejaVuSans.ttf"},
        {.weight = Typeface::regular, .file = "LiberationSans-Regular.ttf"},
        {.weight = Typeface::regular, .file = "AdwaitaSans-Regular.ttf"},
        {.weight = Typeface::regular, .file = "NotoSans[wght].ttf"},

        {.weight = Typeface::semibold, .file = "NotoSans-SemiBold.ttf"},
        {.weight = Typeface::semibold, .file = "NotoSans-Bold.ttf"},
        {.weight = Typeface::semibold, .file = "Cantarell-Bold.otf"},
        {.weight = Typeface::semibold, .file = "DejaVuSans-Bold.ttf"},
        {.weight = Typeface::semibold, .file = "LiberationSans-Bold.ttf"},
        {.weight = Typeface::semibold, .file = "AdwaitaSans-Regular.ttf"},
        {.weight = Typeface::semibold, .file = "NotoSans[wght].ttf"},

        {.weight = Typeface::bold, .file = "NotoSans-Bold.ttf"},
        {.weight = Typeface::bold, .file = "Cantarell-Bold.otf"},
        {.weight = Typeface::bold, .file = "DejaVuSans-Bold.ttf"},
        {.weight = Typeface::bold, .file = "LiberationSans-Bold.ttf"},
        {.weight = Typeface::bold, .file = "AdwaitaSans-Regular.ttf"},
        {.weight = Typeface::bold, .file = "NotoSans[wght].ttf"},

        {.weight = Typeface::mono, .file = "DejaVuSansMono.ttf"},
        {.weight = Typeface::mono, .file = "LiberationMono-Regular.ttf"},
        {.weight = Typeface::mono, .file = "NotoSansMono-Regular.ttf"},
        {.weight = Typeface::mono, .file = "AdwaitaMono-Regular.ttf"},
        {.weight = Typeface::mono, .file = "NotoSansMono[wght].ttf"},

        {.weight = Typeface::monoBold, .file = "DejaVuSansMono-Bold.ttf"},
        {.weight = Typeface::monoBold, .file = "LiberationMono-Bold.ttf"},
        {.weight = Typeface::monoBold, .file = "NotoSansMono-Bold.ttf"},
        {.weight = Typeface::monoBold, .file = "AdwaitaMono-Bold.ttf"},
        {.weight = Typeface::monoBold, .file = "NotoSansMono[wght].ttf"},
#endif
};

// A key for the font cache: the size to a quarter of a pixel is finer than
// anything here asks for.
// The byte length of the UTF-8 character starting at `at`.
size_t step(const std::string_view run, const size_t at) {
    const auto lead = static_cast<unsigned char>(run[at]);
    const size_t wide = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;

    return std::min(wide, run.size() - at);
}

// The code point starting at `at`. Only one or two bytes behind its lead are read, which is all a combining
// mark takes. A longer sequence gives back its lead byte, which is not a mark.
char32_t code_at(const std::string_view run, const size_t at) {
    const auto byte = [&](const size_t index) {
        return index < run.size() ? static_cast<char32_t>(static_cast<unsigned char>(run[index])) : char32_t{0};
    };
    const char32_t lead = byte(at);

    if ((lead & 0xe0U) == 0xc0U) {
        return ((lead & 0x1fU) << 6U) | (byte(at + 1) & 0x3fU);
    }

    if ((lead & 0xf0U) == 0xe0U) {
        return ((lead & 0x0fU) << 12U) | ((byte(at + 1) & 0x3fU) << 6U) | (byte(at + 2) & 0x3fU);
    }

    return lead;
}

// The combining blocks: the diacritics with their extension and supplement, those for symbols, and the half marks.
bool combining(const char32_t code) {
    return (code >= 0x0300 && code <= 0x036f) || (code >= 0x1ab0 && code <= 0x1aff)
           || (code >= 0x1dc0 && code <= 0x1dff) || (code >= 0x20d0 && code <= 0x20ff)
           || (code >= 0xfe20 && code <= 0xfe2f);
}

// Every combining mark is encoded behind one of these lead bytes.
bool may_combine(const std::string_view run) {
    return std::ranges::any_of(run, [](const char letter) {
        const auto lead = static_cast<unsigned char>(letter);

        return lead == 0xcc || lead == 0xcd || lead == 0xe1 || lead == 0xe2 || lead == 0xef;
    });
}

// The byte length of the character at `at` with the combining marks that ride on it.
size_t cluster_step(const std::string_view run, const size_t at) {
    size_t wide = step(run, at);

    while (at + wide < run.size() && combining(code_at(run, at + wide))) {
        wide += step(run, at + wide);
    }

    return wide;
}

// Blend2D applies no GPOS mark attachment, so a mark that keeps an advance, or whose ink is centred at or past
// its origin, stands beside its base. Such a mark is centred over the base and loses its advance. A mark with
// no advance and ink left of its origin is placed by the font.
// NOLINTNEXTLINE(misc-const-correctness): the placements are written through a const buffer's pointer.
bool settle_marks(const BLFont &font, BLGlyphBuffer &buffer, const std::string_view run) {
    if (!may_combine(run)) {
        return false;
    }

    const size_t count = buffer.size();
    const std::uint32_t *ids = buffer.content();
    const BLGlyphInfo *info = buffer.info_data();
    BLGlyphPlacement *placed = buffer.placement_data();
    size_t base = count;
    size_t bounded = count;
    BLBoxI under{};
    int ahead = 0;
    bool moved = false;

    for (size_t at = 0; at < count; ++at) {
        if (!combining(code_at(run, info[at].cluster))) {
            base = at;
            ahead = placed[at].advance.x;

            continue;
        }

        ahead += placed[at].advance.x;

        // A glyph the font lacks may be drawn as a box, which must not cover the base.
        if (base == count || ids[at] == 0) {
            continue;
        }

        BLBoxI over{};

        if (font.get_glyph_bounds(&ids[at], sizeof(std::uint32_t), &over, 1) != BL_SUCCESS
            || (placed[at].advance.x == 0 && over.x0 + over.x1 < 0)) {
            continue;
        }

        if (bounded != base) {
            if (font.get_glyph_bounds(&ids[base], sizeof(std::uint32_t), &under, 1) != BL_SUCCESS) {
                continue;
            }

            bounded = base;
        }

        // A base without ink, a space, centres on its advance.
        const int middle = under.x1 > under.x0 ? (under.x0 + under.x1) / 2 : placed[base].advance.x / 2;

        // The pen stands past the base and the marks between it and this one.
        ahead -= placed[at].advance.x;
        placed[at].placement.x = placed[base].placement.x + middle - ((over.x0 + over.x1) / 2) - ahead;
        placed[at].advance.x = 0;
        moved = true;
    }

    return moved;
}

bool shape_settled(const BLFont &font, BLGlyphBuffer &buffer, const std::string_view run) {
    buffer.set_utf8_text(run.data(), run.size());
    font.shape(buffer);

    return settle_marks(font, buffer, run);
}

// The sideways reach of a run's ink over every glyph where it is placed. Blend2D measures it from the first and
// last glyph alone, at their pens, which misses a mark moved back over its base.
void widen_to_ink(const BLFont &font, const BLGlyphBuffer &buffer, std::vector<BLBoxI> &each, BLBox &ink) {
    const size_t count = buffer.size();

    if (count == 0) {
        return;
    }

    each.resize(count);

    if (font.get_glyph_bounds(buffer.content(), sizeof(std::uint32_t), each.data(), count) != BL_SUCCESS) {
        return;
    }

    const BLGlyphPlacement *placed = buffer.placement_data();
    const double m00 = font.matrix().m00;
    double pen = 0.0;

    for (size_t at = 0; at < count; ++at) {
        if (each[at].x1 > each[at].x0) {
            const double x = pen + placed[at].placement.x;

            ink.x0 = std::min(ink.x0, (x + each[at].x0) * m00);
            ink.x1 = std::max(ink.x1, (x + each[at].x1) * m00);
        }

        pen += placed[at].advance.x;
    }
}

// How many runs, answers and words are kept before the coldest quarter goes.
constexpr size_t SHAPED = 4096;
constexpr size_t ELIDED = 4096;
constexpr size_t WORDS = 4096;

// How many fonts keep a table of glyphs before the one longest unasked for goes.
constexpr size_t TABLES = 8;

// How many composed lines are kept. A screenful and the frames they scroll
// through, not the whole log.
constexpr size_t ROWS = 256;

// How many positions across a pixel a glyph is kept at.
constexpr std::uint32_t SHIFTS = 4;

// Room left either side of a composed line for ink that reaches past its pens.
constexpr int SLACK = 2;

// A glyph's rows are merged into a line this many bytes at a time, as one
// vector operation each.
constexpr int CHUNK = 16;

// The fuller of two coverages, over one chunk: what filling both outlines at
// once would give where they share a pixel. Spelled out for the vector units,
// since a build for size leaves the loop scalar and a screen is a hundred
// thousand of these.
void merge(std::uint8_t *into, const std::uint8_t *from) {
#ifdef TTK_MERGE_SSE2
    const __m128i held = _mm_loadu_si128(reinterpret_cast<const __m128i *>(into));
    const __m128i added = _mm_loadu_si128(reinterpret_cast<const __m128i *>(from));

    // NOLINTNEXTLINE(portability-simd-intrinsics): x86 fast path, the portable loop below is the fallback.
    _mm_storeu_si128(reinterpret_cast<__m128i *>(into), _mm_max_epu8(held, added));
#else
    for (int at = 0; at < CHUNK; ++at) {
        into[at] = std::max(into[at], from[at]);
    }
#endif
}

constexpr std::string_view ELLIPSIS = "\xe2\x80\xa6";

// A glyph's ink, in pixels relative to its origin, whichever way the face is
// scaled and skewed. Blend2D answers the bounds with y already pointing down,
// and the matrix turns it down again, so y goes in the other way.
BLBox ink_of(const BLFont &font, const BLBoxI &design) {
    const BLFontMatrix &m = font.matrix();
    BLBox out{std::numeric_limits<double>::max(),
              std::numeric_limits<double>::max(),
              std::numeric_limits<double>::lowest(),
              std::numeric_limits<double>::lowest()};

    for (const double x : {static_cast<double>(design.x0), static_cast<double>(design.x1)}) {
        for (const double y : {static_cast<double>(-design.y0), static_cast<double>(-design.y1)}) {
            const double px = (m.m00 * x) + (m.m10 * y);
            const double py = (m.m01 * x) + (m.m11 * y);

            out.x0 = std::min(out.x0, px);
            out.y0 = std::min(out.y0, py);
            out.x1 = std::max(out.x1, px);
            out.y1 = std::max(out.y1, py);
        }
    }

    return out;
}

long long key(const int weight, const float size) {
    return (static_cast<long long>(weight) * 100000) + static_cast<long long>(rounded(size * 4.0F));
}

// The directories fontconfig searches by default, those of the user first.
std::vector<std::filesystem::path> font_directories() {
    std::vector<std::filesystem::path> directories;

#if !defined(_WIN32) && !defined(__APPLE__)
    const std::filesystem::path home = Paths::home_directory();
    const std::filesystem::path data = Env::get("XDG_DATA_HOME");

    if (data.is_absolute()) {
        directories.push_back(data / "fonts");
    } else if (!home.empty()) {
        directories.push_back(home / ".local" / "share" / "fonts");
    }

    if (!home.empty()) {
        directories.push_back(home / ".fonts");
    }

    directories.emplace_back("/usr/local/share/fonts");
    directories.emplace_back("/usr/share/fonts");
#endif

    return directories;
}

// Where Debian, Arch and RHEL keep the candidates under a font directory. A machine laid out
// like one of them finds every weight here and is spared the walk.
std::vector<std::filesystem::path> known_directories(const std::span<const std::filesystem::path> directories) {
    std::vector<std::filesystem::path> known;

    for (const std::filesystem::path &directory : directories) {
        for (const char *layout : {
                     "noto",
                     "truetype/noto",
                     "cantarell",
                     "truetype/dejavu",
                     "TTF",
                     "dejavu",
                     "truetype/liberation",
                     "liberation-sans",
                     "liberation-mono",
             }) {
            std::error_code code;

            if (std::filesystem::path here = directory / layout; std::filesystem::is_directory(here, code)) {
                known.push_back(std::move(here));
            }
        }
    }

    return known;
}

// The file to read for each candidate of a weight `held` lacks. A full path stands as it is. A
// bare name is taken from the first directory that holds it at any depth.
std::unordered_map<std::string_view, std::string> locate(const std::span<const std::filesystem::path> directories,
                                                         const std::map<int, BLFontFace> &held) {
    std::unordered_map<std::string_view, std::string> found;
    std::unordered_set<std::string_view> wanted;

    for (const Face &face : FACES) {
        if (held.contains(face.weight)) {
            continue;
        }

        if (std::filesystem::path(face.file).is_absolute()) {
            found.emplace(face.file, face.file);
        } else {
            wanted.insert(face.file);
        }
    }

    if (wanted.empty()) {
        return found;
    }

    for (const std::filesystem::path &directory : directories) {
        std::error_code code;
        std::filesystem::recursive_directory_iterator walk(
                directory, std::filesystem::directory_options::skip_permission_denied, code);

        for (; !code && walk != std::filesystem::recursive_directory_iterator(); walk.increment(code)) {
            const std::string name = walk->path().filename().string();

            if (const auto want = wanted.find(name); want != wanted.end()) {
                found.try_emplace(*want, walk->path().string());
            }
        }
    }

    return found;
}
}

bool Typeface::load() {
    return load(font_directories());
}

bool Typeface::load(const std::span<const std::filesystem::path> directories) {
    const std::vector<std::filesystem::path> known = known_directories(directories);

    for (const Face &face : FACES) {
        for (const std::filesystem::path &directory : known) {
            if (_faces.contains(face.weight)) {
                break;
            }

            BLFontFace loaded;

            if (loaded.create_from_file((directory / face.file).string().c_str()) == BL_SUCCESS) {
                _faces[face.weight] = loaded;
            }
        }
    }

    const std::unordered_map<std::string_view, std::string> found = locate(directories, _faces);

    for (const Face &face : FACES) {
        // The first candidate for a weight that loads is the one kept.
        if (_faces.contains(face.weight)) {
            continue;
        }

        const auto file = found.find(face.file);
        BLFontFace loaded;

        if (file == found.end() || loaded.create_from_file(file->second.c_str()) != BL_SUCCESS) {
            continue;
        }

        _faces[face.weight] = loaded;
    }

    if (_faces.empty()) {
        return false;
    }

    // A weight with nothing of its own falls back to one that did load, so a
    // machine carrying a single face still draws every label.
    for (const int weight : {regular, semibold, bold, mono, monoBold}) {
        if (!_faces.contains(weight)) {
            _faces[weight] = _faces.begin()->second;
        }
    }

    return true;
}

int Typeface::pick(const int weight, const bool fixed) {
    if (!fixed) {
        return weight;
    }

    return weight >= semibold ? monoBold : mono;
}

const BLFont &Typeface::at(const int weight, const float size) {
    const long long at = key(weight, size);
    const auto found = _fonts.find(at);

    if (found != _fonts.end()) {
        return found->second;
    }

    BLFont font;

    // Looked up, not inserted: load() skips a weight it already holds.
    if (const auto face = _faces.find(weight); face != _faces.end()) {
        font.create_from_face(face->second, size);
    }

    return _fonts.emplace(at, std::move(font)).first->second;
}

const BLFont &Typeface::scaled(const BLFont &font, const double scale) {
    if (scale != _scaledAt) {
        _scaled.clear();
        _scaledAt = scale;
    }

    const auto key = reinterpret_cast<std::uintptr_t>(&font);

    if (const auto found = _scaled.find(key); found != _scaled.end()) {
        return *found->second;
    }

    const BLFont *made = &font;

    for (const auto &[weight, face] : _faces) {
        if (face.equals(font.face())) {
            made = &at(weight, font.size() * static_cast<float>(scale));

            break;
        }
    }

    _scaled.emplace(key, made);

    return *made;
}

Typeface::Shaped &Typeface::shaped(const BLFont &font, const std::string_view run) {
    const auto key = reinterpret_cast<std::uintptr_t>(&font);

    if (_maskBytes < (32U << 20U)) {
        if (const auto found = _shaped.find(Cache::RunView{.font = key, .run = run}); found != _shaped.end()) {
            found->second.used = ++_asked;

            return found->second;
        }

        Cache::evict_oldest(_shaped, SHAPED, [this](const Shaped &gone) {
            _maskBytes -= std::min(_maskBytes,
                                   static_cast<size_t>(gone.mask.width()) * static_cast<size_t>(gone.mask.height()));
        });
    } else {
        _shaped.clear();
        _maskBytes = 0;
    }

    Shaped &made = _shaped.try_emplace(Cache::RunKey{.font = key, .run = std::string(run)}).first->second;

    made.used = ++_asked;

    BLTextMetrics metrics{};

    const bool moved = shape_settled(font, made.buffer, run);

    if (font.get_text_metrics(made.buffer, metrics) == BL_SUCCESS) {
        made.width = static_cast<float>(metrics.advance.x);
        made.ink = metrics.bounding_box;

        if (moved) {
            widen_to_ink(font, made.buffer, _bounds, made.ink);
        }
    }

    return made;
}

namespace {

// The rows of an A8 mask with any coverage, across its whole width. Empty when there is none.
BLRectI inked_rows(const BLImage &mask) {
    BLImageData data{};

    if (mask.get_data(&data) != BL_SUCCESS) {
        return BLRectI{0, 0, mask.width(), mask.height()};
    }

    const auto blank = [&](const int y) {
        const auto *row =
                static_cast<const std::uint8_t *>(data.pixel_data) + (static_cast<std::ptrdiff_t>(y) * data.stride);

        return std::all_of(row, row + data.size.w, [](const std::uint8_t cover) { return cover == 0; });
    };

    int first = 0;
    int last = data.size.h;

    while (first < last && blank(first)) {
        ++first;
    }

    while (last > first && blank(last - 1)) {
        --last;
    }

    return BLRectI{0, first, data.size.w, last - first};
}

// Blend2D fills a mask only where it lands square on the pixels.
bool maskable(const BLContext &context, const BLPoint origin) {
    const BLMatrix2D &at = context.final_transform();

    if (at.type() > BL_TRANSFORM_TYPE_TRANSLATE) {
        return false;
    }

    const double x = static_cast<double>(rounded(origin.x)) + at.m20;
    const double y = static_cast<double>(rounded(origin.y)) + at.m21;

    return x == std::floor(x) && y == std::floor(y);
}

}

void Typeface::lay(BLContext &context, const BLFont &font, Shaped &made, const BLPoint origin, const BLRgba32 tone) {
    if (!maskable(context, origin)) {
        context.fill_glyph_run(origin, font, made.buffer.glyph_run(), tone);

        return;
    }

    if (!made.masked) {
        made.masked = true;

        // The metrics box is only ever sideways.
        const MaskRows rows = mask_rows(font);

        const int left = static_cast<int>(std::floor(made.ink.x0)) - 1;
        const int top = -rows.above;
        const int wide = static_cast<int>(std::ceil(made.ink.x1)) - left + 1;
        const int tall = rows.above + rows.below;

        if (wide > 0 && tall > 0 && made.mask.create(wide, tall, BL_FORMAT_A8) == BL_SUCCESS) {
            BLContext into(made.mask);

            into.clear_all();
            into.fill_glyph_run(BLPoint{static_cast<double>(-left), static_cast<double>(-top)},
                                font,
                                made.buffer.glyph_run(),
                                BLRgba32(0xffffffff));
            into.end();

            made.maskAt = BLPointI{left, top};
            made.inked = inked_rows(made.mask);
            _maskBytes += static_cast<size_t>(wide) * static_cast<size_t>(tall);
        }
    }

    if (made.mask.is_empty() || made.inked.h <= 0) {
        return;
    }

    // Whole pixels: the mask was rendered against an origin on one, and a run a
    // fraction over lands blurred rather than a fraction over.
    context.fill_mask(BLPointI{static_cast<int>(rounded(origin.x)) + made.maskAt.x,
                               static_cast<int>(rounded(origin.y)) + made.maskAt.y + made.inked.y},
                      made.mask,
                      made.inked,
                      tone);
}

float Typeface::width(const BLFont &font, const std::string_view run) {
    return run.empty() ? 0.0F : shaped(font, run).width;
}

float Typeface::width_once(const BLFont &font, const std::string_view run) {
    if (run.empty()) {
        return 0.0F;
    }

    BLTextMetrics metrics{};

    shape_settled(font, _scratch, run);

    return font.get_text_metrics(_scratch, metrics) == BL_SUCCESS ? static_cast<float>(metrics.advance.x) : 0.0F;
}

float Typeface::width_word(const BLFont &font, const std::string_view word) {
    if (word.empty()) {
        return 0.0F;
    }

    auto [held, fresh] = Cache::run_entry(
            _words, Cache::RunView{.font = reinterpret_cast<std::uintptr_t>(&font), .run = word}, WORDS);

    held.used = ++_asked;

    if (fresh) {
        held.width = width_once(font, word);
    }

    return held.width;
}

const std::string &
Typeface::elide(const BLFont &font, const std::string_view run, const float room, const float tracking) {
    // The answer is kept, not the candidates: a label elides to the same string every
    // paint, and putting the candidates in the shape cache would evict what is drawn.
    const auto wide = static_cast<std::uint64_t>(rounded(room * 4.0));
    const auto space = static_cast<std::uint32_t>(rounded(tracking * 16.0));

    auto [held, fresh] = Cache::run_entry(_elided,
                                          Cache::RunView{
                                                  .font = reinterpret_cast<std::uintptr_t>(&font),
                                                  .at = static_cast<std::int64_t>((wide << 32U) | space),
                                                  .run = run,
                                          },
                                          ELIDED);

    held.used = ++_asked;

    if (fresh) {
        held.text = elide_once(font, run, room, tracking);
    }

    return held.text;
}

std::string
Typeface::elide_once(const BLFont &font, const std::string_view run, const float room, const float tracking) {
    // Candidates are measured but never drawn, so they are not kept: eliding a path
    // would otherwise fill the shape cache with runs nothing asks for again.
    const auto measure = [&](const std::string_view text) {
        return tracking > 0.0F ? width_tracked(font, text, tracking) : width_once(font, text);
    };

    if ((tracking > 0.0F ? width_tracked(font, run, tracking) : width(font, run)) <= room) {
        return std::string(run);
    }

    // Where a character may be cut. A prefix only grows wider as it lengthens, so
    // the longest one that fits is found by bisection rather than one cut at a time.
    _cuts.clear();
    _cuts.push_back(0);

    for (size_t at = 0; at < run.size();) {
        at += cluster_step(run, at);
        _cuts.push_back(at);
    }

    std::string candidate;
    size_t low = 0;
    size_t high = _cuts.size();
    size_t best = _cuts.size();

    while (low < high) {
        const size_t mid = low + ((high - low) / 2);

        candidate.assign(run.substr(0, _cuts[mid]));
        candidate += "\xe2\x80\xa6";

        if (measure(candidate) <= room) {
            best = mid;
            low = mid + 1;
        } else {
            high = mid;
        }
    }

    if (best == _cuts.size()) {
        return {};
    }

    candidate.assign(run.substr(0, _cuts[best]));
    candidate += "\xe2\x80\xa6";

    return candidate;
}

float Typeface::width_tracked(const BLFont &font, const std::string_view run, const float tracking) {
    float total = 0.0F;

    for (size_t at = 0; at < run.size();) {
        const size_t wide = cluster_step(run, at);

        total += width(font, run.substr(at, wide)) + tracking;
        at += wide;
    }

    // The tracking after the last character is not part of the run.
    return run.empty() ? 0.0F : total - tracking;
}

void Typeface::draw_tracked(BLContext &context,
                            const BLFont &font,
                            const BLPoint top,
                            const std::string_view run,
                            const BLRgba32 tone,
                            const float tracking) {
    if (const Pixels::Window pixels{context}) {
        draw_tracked(context,
                     scaled(font, pixels.factor()),
                     pixels.point(top),
                     run,
                     tone,
                     static_cast<float>(tracking * pixels.factor()));

        return;
    }

    const BLFontMetrics metrics = font.metrics();
    const double baseline = std::floor(top.y + metrics.ascent + 0.5);
    double x = top.x;

    for (size_t at = 0; at < run.size();) {
        const size_t wide = cluster_step(run, at);
        Shaped &one = shaped(font, run.substr(at, wide));

        lay(context, font, one, BLPoint{x, baseline}, tone);

        x += one.width + tracking;
        at += wide;
    }
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static): see the header.
float Typeface::line_height(const BLFont &font) const {
    const BLFontMetrics metrics = font.metrics();

    return metrics.ascent + metrics.descent;
}

float Typeface::caps(const BLFont &font) {
    const BLFontMetrics &metrics = font.metrics();

    if (metrics.cap_height > 0.0F) {
        return metrics.cap_height;
    }

    const BLFontFace &face = font.face();
    const auto found = _capitals.find(face.unique_id());
    float top = 0.0F;

    if (found != _capitals.end()) {
        top = found->second;
    } else {
        BLGlyphBuffer letter;
        BLBoxI bounds{};

        letter.set_utf8_text("H", 1);

        // A face without an H maps it to glyph 0, whose box says nothing about capitals.
        if (font.map_text_to_glyphs(letter) == BL_SUCCESS && letter.size() == 1 && letter.content()[0] != 0
            && font.get_glyph_bounds(letter.content(), sizeof(std::uint32_t), &bounds, 1) == BL_SUCCESS) {
            top = static_cast<float>(std::max(std::abs(bounds.y0), std::abs(bounds.y1)));
        }

        _capitals.emplace(face.unique_id(), top);
    }

    const auto units = static_cast<float>(face.units_per_em());

    // A face with no H, or none loaded, falls back on the share of the ascent capitals usually take.
    return top > 0.0F && units > 0.0F ? top * font.size() / units : metrics.ascent * 0.72F;
}

double Typeface::baseline(const BLFont &font, const double middle) {
    return std::floor(middle + (static_cast<double>(caps(font)) / 2.0) + 0.5);
}

double Typeface::bleed(const BLFont &font) {
    const BLFontMetrics metrics = font.metrics();
    const MaskRows rows = mask_rows(font);

    // The baseline is the line's top plus its ascent rounded to a whole pixel, so up to half a pixel out.
    return std::max(static_cast<double>(rows.above) - static_cast<double>(metrics.ascent),
                    static_cast<double>(rows.below) - static_cast<double>(metrics.descent))
           + 0.5;
}

Typeface::MaskRows Typeface::mask_rows(const BLFont &font) {
    // Up and down come from the face, whichever of its ascent and its farthest glyph reaches
    // further on each side. The glyph extremes point down, so the one above is negative. A
    // pixel of room each way for the antialiasing to fall into.
    const BLFontMetrics face = font.metrics();
    const auto low = static_cast<double>(std::min(face.y_min, face.y_max));
    const auto high = static_cast<double>(std::max(face.y_min, face.y_max));
    const double rise = std::max(static_cast<double>(face.ascent), -low);
    const double fall = std::max(static_cast<double>(face.descent), high);

    return MaskRows{
            .above = static_cast<int>(std::ceil(rise)) + 1,
            .below = static_cast<int>(std::ceil(fall)) + 1,
    };
}

void Typeface::draw(
        BLContext &context, const BLFont &font, const BLPoint top, const std::string_view run, const BLRgba32 tone) {
    if (run.empty()) {
        return;
    }

    if (const Pixels::Window pixels{context}) {
        draw(context, scaled(font, pixels.factor()), pixels.point(top), run, tone);

        return;
    }

    const BLFontMetrics metrics = font.metrics();

    lay(context, font, shaped(font, run), BLPoint{top.x, std::floor(top.y + metrics.ascent + 0.5)}, tone);
}

void Typeface::draw_centred(BLContext &context,
                            const BLFont &font,
                            const BLPoint top,
                            const float height,
                            const std::string_view run,
                            const BLRgba32 tone) {
    if (run.empty()) {
        return;
    }

    if (const Pixels::Window pixels{context}) {
        draw_centred(context,
                     scaled(font, pixels.factor()),
                     pixels.point(top),
                     static_cast<float>(height * pixels.factor()),
                     run,
                     tone);

        return;
    }

    const double on = baseline(font, top.y + (static_cast<double>(height) / 2.0));

    lay(context, font, shaped(font, run), BLPoint{top.x, on}, tone);
}

Typeface::Glyphs &Typeface::glyphs(const BLFont &font) {
    if (const auto found = _glyphs.find(reinterpret_cast<std::uintptr_t>(&font)); found != _glyphs.end()) {
        found->second.used = ++_asked;

        return found->second;
    }

    Cache::evict_oldest(_glyphs, TABLES);

    Glyphs &table = _glyphs[reinterpret_cast<std::uintptr_t>(&font)];

    table.used = ++_asked;

    return table;
}

void Typeface::make(const BLFont &font, const std::uint32_t id, const std::uint32_t shift, Glyph &into) {
    into.made = true;

    BLBoxI design{};

    if (font.get_glyph_bounds(&id, sizeof(id), &design, 1) != BL_SUCCESS || design.x1 <= design.x0
        || design.y1 <= design.y0) {
        return;
    }

    const BLBox ink = ink_of(font, design);
    const double slide = static_cast<double>(shift) / SHIFTS;

    // A pixel of room each way for the antialiasing to fall into.
    const int left = static_cast<int>(std::floor(ink.x0 + slide)) - 1;
    const int top = static_cast<int>(std::floor(ink.y0)) - 1;
    const int wide = static_cast<int>(std::ceil(ink.x1 + slide)) - left + 2;
    const int tall = static_cast<int>(std::ceil(ink.y1)) - top + 2;

    BLImage mask;

    if (mask.create(wide, tall, BL_FORMAT_A8) != BL_SUCCESS) {
        return;
    }

    std::uint32_t one = id;
    BLGlyphPlacement still{};
    BLGlyphRun run{};

    run.glyph_data = &one;
    run.placement_data = &still;
    run.size = 1;
    run.placement_type = BL_GLYPH_PLACEMENT_TYPE_ADVANCE_OFFSET;
    run.glyph_advance = sizeof(one);
    run.placement_advance = sizeof(still);

    BLContext raster(mask);

    raster.clear_all();
    raster.fill_glyph_run(BLPoint{slide - left, static_cast<double>(-top)}, font, run, BLRgba32(0xffffffff));
    raster.end();

    BLImageData data{};

    if (mask.get_data(&data) != BL_SUCCESS) {
        return;
    }

    into.stride = ((wide + CHUNK - 1) / CHUNK) * CHUNK;
    into.pixels.assign(static_cast<size_t>(into.stride) * static_cast<size_t>(tall), 0);

    for (int y = 0; y < tall; ++y) {
        std::memcpy(into.pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(into.stride)),
                    static_cast<const std::uint8_t *>(data.pixel_data) + (static_cast<std::ptrdiff_t>(y) * data.stride),
                    static_cast<size_t>(wide));
    }

    into.wide = wide;
    into.tall = tall;
    into.at = BLPointI{left, top};
}

Typeface::Cut Typeface::shape_to(const BLFont &font, const std::string_view run, const double room) {
    const double m00 = font.matrix().m00;

    shape_settled(font, _scratch, run);

    const size_t count = _scratch.size();
    const BLGlyphPlacement *placed = _scratch.placement_data();

    _pens.resize(count + 1);

    double pen = 0.0;

    for (size_t at = 0; at < count; ++at) {
        _pens[at] = pen;
        pen += placed[at].advance.x * m00;
    }

    _pens[count] = pen;

    Cut cut{.shown = count};

    if (pen <= room) {
        return cut;
    }

    // Cut where it would pass the room, with the ellipsis in the last of it.
    const Shaped &dots = shaped(font, ELLIPSIS);

    cut.dotWide = dots.width;
    cut.dot = dots.buffer.size() > 0 ? dots.buffer.content()[0] : 0;

    for (cut.shown = 0; cut.shown < count && _pens[cut.shown + 1] + cut.dotWide <= room; ++cut.shown) {
    }

    cut.made = cut.shown < count;

    return cut;
}

void Typeface::draw_once(BLContext &context,
                         const BLFont &font,
                         const BLPoint top,
                         const std::string_view run,
                         const BLRgba32 tone,
                         const double room) {
    if (run.empty() || room <= 0.0) {
        return;
    }

    if (const Pixels::Window pixels{context}) {
        draw_once(context, scaled(font, pixels.factor()), pixels.point(top), run, tone, room * pixels.factor());

        return;
    }

    const BLPoint origin{top.x, std::floor(top.y + font.metrics().ascent + 0.5)};

    if (!maskable(context, origin)) {
        const Cut cut = shape_to(font, run, room);
        BLGlyphRun part = _scratch.glyph_run();

        part.size = cut.shown;
        context.fill_glyph_run(origin, font, part, tone);

        if (cut.made) {
            context.fill_glyph_run(BLPoint{origin.x + _pens[cut.shown], origin.y},
                                   font,
                                   shaped(font, ELLIPSIS).buffer.glyph_run(),
                                   tone);
        }

        return;
    }

    const Row &made = composed(font, run, room);

    if (!made.mask.is_empty() && made.rows > 0) {
        context.fill_mask(BLPointI{static_cast<int>(rounded(origin.x)) + made.at.x,
                                   static_cast<int>(rounded(origin.y)) + made.at.y + made.top},
                          made.mask,
                          BLRectI{0, made.top, made.wide, made.rows},
                          tone);
    }
}

void Typeface::draw_once(BLContext &context,
                         const BLFont &font,
                         const BLPoint top,
                         const std::string_view run,
                         const BLRgba32 tone,
                         const double room,
                         const std::span<const Band> bands) {
    if (bands.empty()) {
        draw_once(context, font, top, run, tone, room);

        return;
    }

    if (run.empty() || room <= 0.0) {
        return;
    }

    if (const Pixels::Window pixels{context}) {
        const double scale = pixels.factor();

        _bands.clear();

        for (const Band &band : bands) {
            _bands.push_back(Band{.from = band.from * scale, .to = band.to * scale, .tone = band.tone});
        }

        draw_once(context, scaled(font, scale), pixels.point(top), run, tone, room * scale, _bands);

        return;
    }

    const BLPoint origin{top.x, std::floor(top.y + font.metrics().ascent + 0.5)};

    if (!maskable(context, origin)) {
        const MaskRows rows = mask_rows(font);
        const double high = origin.y - rows.above;
        const auto tall = static_cast<double>(rows.above + rows.below);
        double reached = 0.0;

        const auto stretch = [&](const double from, const double to, const BLRgba32 ink) {
            if (to <= from) {
                return;
            }

            context.save();
            context.clip_to_rect(BLRect{top.x + from, high, to - from, tall});
            draw_once(context, font, top, run, ink, room);
            context.restore();
        };

        for (const Band &band : bands) {
            stretch(reached, band.from, tone);
            stretch(std::max(reached, band.from), band.to, band.tone);
            reached = std::max(reached, band.to);
        }

        stretch(reached, room + (2.0 * tall), tone);

        return;
    }

    const Row &made = composed(font, run, room);

    if (made.mask.is_empty() || made.rows <= 0) {
        return;
    }

    const int left = static_cast<int>(rounded(origin.x)) + made.at.x;
    const int high = static_cast<int>(rounded(origin.y)) + made.at.y + made.top;
    int column = 0;

    const auto blit = [&](const double edge, const BLRgba32 ink) {
        const int to = std::clamp(static_cast<int>(rounded(top.x + edge)) - left, column, made.wide);

        if (to > column) {
            context.fill_mask(
                    BLPointI{left + column, high}, made.mask, BLRectI{column, made.top, to - column, made.rows}, ink);
        }

        column = to;
    };

    for (const Band &band : bands) {
        blit(band.from, tone);
        blit(band.to, band.tone);
    }

    if (column < made.wide) {
        context.fill_mask(BLPointI{left + column, high},
                          made.mask,
                          BLRectI{column, made.top, made.wide - column, made.rows},
                          tone);
    }
}

Typeface::Row &Typeface::composed(const BLFont &font, const std::string_view run, const double room) {
    auto [made, fresh] = Cache::run_entry(_rows,
                                          Cache::RunView{
                                                  .font = reinterpret_cast<std::uintptr_t>(&font),
                                                  .at = rounded(room * 4.0),
                                                  .run = run,
                                          },
                                          ROWS);

    made.used = ++_asked;

    if (fresh) {
        compose(font, shape_to(font, run, room), room, made);
    }

    return made;
}

void Typeface::compose(const BLFont &font, const Cut &cut, const double room, Row &into) {
    const BLFontMatrix &scale = font.matrix();
    const std::uint32_t *ids = _scratch.content();
    const BLGlyphPlacement *placed = _scratch.placement_data();

    const MaskRows rows = mask_rows(font);
    const int above = rows.above;
    const int tall = rows.above + rows.below;
    const double reach = std::min(room, cut.made ? _pens[cut.shown] + cut.dotWide : _pens.back());
    const int wide = static_cast<int>(std::ceil(reach)) + (SLACK * 2);

    // Wider than shown by a chunk, so a glyph at the right edge is merged whole.
    const int span = wide + CHUNK;

    if (wide <= 0 || tall <= 0 || into.mask.create(span, tall, BL_FORMAT_A8) != BL_SUCCESS) {
        return;
    }

    BLImageData data{};

    if (into.mask.make_mutable(&data) != BL_SUCCESS) {
        into.mask.reset();

        return;
    }

    auto *pixels = static_cast<std::uint8_t *>(data.pixel_data);
    const std::ptrdiff_t stride = data.stride;

    for (int y = 0; y < tall; ++y) {
        std::memset(pixels + (y * stride), 0, static_cast<size_t>(span));
    }

    std::vector<Glyph> &held = glyphs(font).held;
    int reached = tall;
    int bottom = 0;

    const auto stamp = [&](const std::uint32_t id, const double pen, const int lift) {
        const double whole = std::floor(pen);
        auto shift = static_cast<std::uint32_t>(rounded((pen - whole) * SHIFTS));
        int column = static_cast<int>(whole) + SLACK;

        if (shift == SHIFTS) {
            shift = 0;
            column += 1;
        }

        const size_t slot = (static_cast<size_t>(id) * SHIFTS) + shift;

        if (slot >= held.size()) {
            held.resize(slot + 1);
        }

        Glyph &one = held[slot];

        if (!one.made) {
            make(font, id, shift, one);
        }

        if (one.pixels.empty()) {
            return;
        }

        const int dx = column + one.at.x;
        const int dy = above + one.at.y + lift;
        const int from = std::max(0, -dy);
        const int to = std::min(one.tall, tall - dy);

        if (to > from) {
            reached = std::min(reached, dy + from);
            bottom = std::max(bottom, dy + to);
        }

        if (dx >= 0 && dx + one.stride <= span) {
            for (int y = from; y < to; ++y) {
                const std::uint8_t *src =
                        one.pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(one.stride));
                std::uint8_t *dst = pixels + ((dy + y) * stride) + dx;

                for (int chunk = 0; chunk < one.stride; chunk += CHUNK) {
                    merge(dst + chunk, src + chunk);
                }
            }

            return;
        }

        // Over an edge of the line: only what lands inside it.
        const int first = std::max(0, -dx);
        const int last = std::min(one.wide, span - dx);

        for (int y = from; y < to; ++y) {
            const std::uint8_t *src = one.pixels.data() + (static_cast<size_t>(y) * static_cast<size_t>(one.stride));
            std::uint8_t *dst = pixels + ((dy + y) * stride) + dx;

            for (int x = first; x < last; ++x) {
                dst[x] = std::max(dst[x], src[x]);
            }
        }
    };

    for (size_t at = 0; at < cut.shown; ++at) {
        stamp(ids[at],
              _pens[at] + (placed[at].placement.x * scale.m00),
              static_cast<int>(rounded(placed[at].placement.y * scale.m11)));
    }

    if (cut.made && cut.dot != 0) {
        stamp(cut.dot, _pens[cut.shown], 0);
    }

    into.at = BLPointI{-SLACK, -above};
    into.wide = wide;
    into.tall = tall;
    into.top = std::min(reached, bottom);
    into.rows = std::max(0, bottom - reached);
}

size_t Typeface::nearest(const BLFont &font, const std::string_view run, const float x) {
    if (run.empty()) {
        return 0;
    }

    shape_settled(font, _scratch, run);

    const size_t count = _scratch.size();
    const BLGlyphPlacement *placed = _scratch.placement_data();
    const BLGlyphInfo *info = _scratch.info_data();
    const double m00 = font.matrix().m00;
    const bool marks = may_combine(run);

    size_t best = 0;
    double closest = std::numeric_limits<double>::max();
    double pen = 0.0;

    for (size_t at = 0; at < count; ++at) {
        // The offset before a mark falls inside its base's character.
        if (const double gap = std::abs(pen - x);
            gap < closest && !(marks && combining(code_at(run, info[at].cluster)))) {
            closest = gap;
            best = info[at].cluster;
        }

        pen += placed[at].advance.x * m00;
    }

    return std::abs(pen - x) < closest ? run.size() : std::min(best, run.size());
}
}
