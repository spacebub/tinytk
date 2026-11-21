// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_TOOLKIT_RICHTEXT_H
#define TTK_TOOLKIT_RICHTEXT_H


#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <blend2d/blend2d.h>

#include "ttk/toolkit/Painter.h"

namespace ttk {
class Typeface;

//! A document of styled text, shown by \ref TextView::set_rich(): paragraphs, headings, code, tables, rules, quotes
//! and lists.
//!
//! It is built block by block. \ref paragraph(), \ref heading(), \ref code(), \ref table() and \ref rule() each start
//! a block, and \ref text() adds to the block started last. \ref quote() and \ref item() indent every block after them
//! until the matching \ref close(). Text is UTF-8.
class RichText {
public:
    //! Styles of text, combined with `|`.
    enum Style : std::uint8_t {
        Plain = 0,
        Strong = 1U << 0U,
        Emphasis = 1U << 1U,
        Code = 1U << 2U,
        Struck = 1U << 3U,
    };

    //! Returns the styles of `one` and `other` together.
    friend constexpr Style operator|(const Style one, const Style other) {
        return static_cast<Style>(static_cast<unsigned>(one) | static_cast<unsigned>(other));
    }

    //! Colours of text and bars, taken from the palette at each paint so they follow the theme.
    enum class Tone : std::uint8_t {
        Text,
        Muted,
        Accent,
        Border,
        Success,
        Warning,
        Danger,
    };

    //! Marks drawn before a list item.
    enum class Marker : std::uint8_t {
        Disc,
        Ring,
        Square,
        Box,
        Ticked,
    };

    //! Starts a paragraph in `tone`.
    void paragraph(Tone tone = Tone::Text);

    //! Starts a heading of `level`, from 1 for the largest to 6, in `tone`.
    void heading(int level, Tone tone = Tone::Text);

    //! Starts a block of code. Its text keeps its spaces and line breaks, a tab takes four spaces, and a line too
    //! long for the view is cut between characters.
    void code();

    //! Starts a table of `columns` columns. Its cells follow through \ref cell(), row by row.
    void table(size_t columns);

    //! Starts the next cell of the table started last, placed by `align` and set bold when `head`.
    void cell(Align align = Align::Start, bool head = false);

    //! Adds a horizontal rule.
    void rule();

    //! Opens a quote, drawn with a bar in `bar`.
    void quote(Tone bar = Tone::Border);

    //! Opens a list item drawn with `marker`.
    void item(Marker marker);

    //! Opens a list item drawn with `number` as its marker, such as `3.`.
    void item(std::string number);

    //! Closes the quote or list item opened last.
    void close();

    //! Puts the next block close under the one before it, as the items of a compact list are.
    void tighten();

    //! Adds `text` in `style` to the block started last, or to a new paragraph when \ref rule(), \ref quote(),
    //! \ref item() or \ref close() came after it. A `\n` breaks the line.
    void text(std::string_view text, Style style = Plain);

    //! Adds `text` as \ref text() does, drawn in the accent colour. A click on it in a \ref TextView follows
    //! `target`.
    void link(std::string_view text, std::string_view target, Style style = Plain);

    //! Names the block started last as the target of a link to `#name`.
    void anchor(std::string name);

private:
    friend class TextView;

    struct Spot {
        size_t row = 0;
        size_t at = 0;

        auto operator<=>(const Spot &) const = default;
        bool operator==(const Spot &) const = default;
    };

    enum class Gap : std::uint8_t {
        None,
        Small,
        Normal,
        Large,
    };

    // A stretch of inline text in one style. The runs of a body cover its text end to end.
    struct Run {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::uint8_t style = 0;
        std::int32_t link = -1;
    };

    struct Inline {
        std::string text{};
        std::vector<Run> runs{};
    };

    struct Cell {
        Inline body{};
        Align align = Align::Start;
        bool head = false;
    };

    struct Deco {
        enum class Kind : std::uint8_t {
            Fill,
            Round,
            Disc,
            Ring,
            Square,
            Box,
            Ticked,
            Number,
        };

        Kind kind = Kind::Fill;
        Tone tone = Tone::Border;
        BLRect box{};
        std::string label{};
    };

    // A quote or a list item, which indents the blocks inside it.
    struct Frame {
        enum class Kind : std::uint8_t {
            Quote,
            Item,
        };

        Kind kind = Kind::Quote;
        Tone tone = Tone::Border;
        Deco::Kind marker = Deco::Kind::Disc;
        std::string number{};

        // Set by fold() at the first block inside.
        bool seen = false;
        double x = 0.0;
        double top = 0.0;
        double bottom = 0.0;
    };

    struct Leaf {
        enum class Kind : std::uint8_t {
            Text,
            Code,
            Rule,
            Table,
        };

        Kind kind = Kind::Text;
        std::uint8_t level = 0;
        Gap gap = Gap::None;
        Tone tone = Tone::Text;
        std::vector<std::uint32_t> frames{};
        Inline body{};
        std::vector<Cell> cells{};
        size_t columns = 0;

        double top = 0.0;
    };

    struct Piece {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        float x = 0.0F;
        float w = 0.0F;
        int weight = 0;
        float size = 0.0F;
        std::uint8_t style = 0;
        std::int32_t link = -1;
    };

    // What a copy puts between a line and the one before it.
    enum class Joint : std::uint8_t {
        None,
        Space,
        Break,
        Para,
        Tab,
    };

    struct Line {
        std::string text{};
        std::vector<Piece> pieces{};
        double x = 0.0;
        double y = 0.0;
        double w = 0.0;
        double h = 0.0;
        double base = 0.0;
        // The rows of a table share one band, which keeps bands in order down the document.
        double bandTop = 0.0;
        double bandBottom = 0.0;
        Tone tone = Tone::Text;
        Joint joint = Joint::None;
    };

    struct Setting {
        double x = 0.0;
        double room = 0.0;
        float size = 0.0F;
        bool heading = false;
        double step = 0.0;
        double base = 0.0;
        Tone tone = Tone::Text;
        Align align = Align::Start;
    };

    Leaf &start(Leaf::Kind kind, Gap gap);
    void add(std::string_view text, Style style, std::string_view target);
    Inline &body();
    void open(Frame frame);

    // Lays the document out `width` wide with prose at `size` pixels and returns its height. A repeated call with
    // the same width, size and heading weight costs nothing.
    double fold(Typeface &type, double width, float size);
    void paint(const Painter &painter, BLPoint origin, Spot from, Spot to) const;
    [[nodiscard]] Spot spot_at(Typeface &type, double x, double y) const;
    [[nodiscard]] std::string copy(Spot from, Spot to) const;
    [[nodiscard]] Spot end() const;
    [[nodiscard]] const std::string *link_at(double x, double y) const;
    [[nodiscard]] std::optional<double> target(std::string_view name) const;

    static BLRgba32 colour(Tone tone);
    static float size_of(std::uint8_t style, float size);
    static Setting setting(Typeface &type, const BLFont &font, float size, double leading);
    [[nodiscard]] int weight_of(std::uint8_t style, bool heading) const;
    [[nodiscard]] double code_pad() const;

    void flow(Typeface &type, const Inline &body, const Setting &set, double &y, Joint joint);
    void lay_code(Typeface &type, const Leaf &leaf, double x, double room, double &y, Joint joint);
    void lay_table(Typeface &type, const Leaf &leaf, double x, double room, double &y, Joint joint);
    double natural(Typeface &type, const Inline &body, const Setting &set);
    void marker(Typeface &type, const Frame &frame, size_t first);
    [[nodiscard]] size_t line_at(double x, double y) const;

    std::vector<Leaf> _leaves;
    std::vector<Frame> _frames;
    std::vector<std::string> _links;
    std::vector<std::pair<std::string, size_t>> _anchors;

    std::vector<std::uint32_t> _open;
    // Whether text goes to the last block, or to its last cell in a table.
    bool _filling = false;
    Gap _gap = Gap::Normal;

    std::vector<Line> _lines;
    std::vector<Deco> _decos;
    double _height = 0.0;
    double _tallest = 0.0;

    double _width = -1.0;
    float _size = 0.0F;
    int _headingWeight = 0;
};
}


#endif //TTK_TOOLKIT_RICHTEXT_H
