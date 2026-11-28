// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#include <algorithm>
#include <utility>

#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/controls/GlyphButton.h"
#include "ttk/toolkit/controls/Label.h"
#include "ttk/toolkit/controls/Stepper.h"

#include "ttk/draw/Glyphs.h"
#include "ttk/system/Text.h"
#include "ttk/toolkit/layout/Box.h"

namespace ttk {
namespace {

// Drawn only while typed in. The stepper paints the value otherwise.
class Entry : public TextBox {
public:
    using TextBox::TextBox;

    void paint(const Painter &painter) override {
        if (focused()) {
            TextBox::paint(painter);
        }
    }
};

}

Stepper::Stepper(std::string label, std::function<void(int)> stepped)
    : Box(Flow::Column), _stepped(std::move(stepped)) {
    spacing(6.0);

    minWidth = 170.0;

    _caption = append(std::make_unique<Label>(std::move(label)));
    _caption->section();
    _caption->set_visible(!_caption->text().empty());

    Box *frame = append(Box::row());

    frame->fixedHeight = Theme::control;
    frame->pad(4.0, 0.0);
    frame->cross(Place::Centre);

    _less = frame->append(std::make_unique<GlyphButton>(Glyphs::Glyph::Minus, [this] { step(-1); }));
    _less->size(30.0);
    _less->fixedWidth = 30.0;
    _less->fixedHeight = 30.0;

    frame->append(Box::row())->align(Place::Centre)->stretch = 1.0;

    _more = frame->append(std::make_unique<GlyphButton>(Glyphs::Glyph::Plus, [this] { step(1); }));
    _more->size(30.0);
    _more->fixedWidth = 30.0;
    _more->fixedHeight = 30.0;
}

Stepper *Stepper::range(const int from, const int to) {
    _from = from;
    _to = to;

    refresh();

    return this;
}

Stepper *Stepper::clearable(const int offValue, std::string placeholder) {
    _clearable = true;
    _off = offValue;
    _placeholder = std::move(placeholder);

    refresh();

    return this;
}

Stepper *Stepper::tooltip(const std::string_view text) {
    hint = text;

    return this;
}

Stepper *Stepper::editable() {
    Widget *middle = children().back()->children()[1].get();

    _input = middle->append(std::make_unique<Entry>([this](const std::string &text) { typed(text); }));
    _input->select_on_focus()->mono()->fixedWidth = 40.0;
    _input->unfocused = [this] { _input->set_text(shown()); };
    _input->set_text(shown());
    _input->accepted = [this] { root()->focus(nullptr); };

    return this;
}

void Stepper::typed(const std::string &text) const {
    if (!_stepped) {
        return;
    }

    if (Text::trim(text).empty() && _clearable) {
        _stepped(_off);
    } else if (Text::is_int(text)) {
        const int number = Text::to_int(text);

        _stepped(_clearable && number < _from ? _off : std::clamp(number, _from, _to));
    }
}

void Stepper::set_value(const int value) {
    if (_value == value) {
        return;
    }

    _value = value;

    if (_input != nullptr && !_input->focused()) {
        _input->set_text(shown());
    }

    refresh();
    invalidate();
}

void Stepper::step(const int by) const {
    // Out of the input, so the stepped value shows at once.
    if (_input != nullptr && _input->focused()) {
        root()->focus(nullptr);
    }

    if (unset()) {
        if (by > 0 && _stepped) {
            _stepped(_from);
        }

        return;
    }

    if (_value + by < _from) {
        if (_clearable && _stepped) {
            _stepped(_off);
        }
    } else if (_value + by <= _to && _stepped) {
        _stepped(_value + by);
    }
}

double Stepper::natural_width(Typeface &type) {
    return fixedWidth >= 0.0 ? fixedWidth : std::max(170.0, Box::natural_width(type));
}

void Stepper::arrange(Typeface &type) {
    Box::arrange(type);

    _frame = children().back()->box();

    refresh();
}

void Stepper::refresh() const {
    if (_input != nullptr) {
        _input->set_enabled(enabled());
    }

    _less->set_enabled(enabled() && !unset() && (_clearable || _value > _from));
    _more->set_enabled(enabled() && (unset() || _value < _to));
}

void Stepper::paint(const Painter &painter) {
    const Theme::Palette &palette = Theme::palette();
    const double dim = enabled() ? 1.0 : 0.45;

    painter.round(_frame, Theme::radiusSmall, Theme::alpha(palette.field, dim));
    painter.outline(
            _frame, Theme::radiusSmall, 1.0, Theme::alpha(hovered() ? palette.borderStrong : palette.border, dim));

    const std::string number = shown();
    const std::string_view said = unset() ? std::string_view(_placeholder) : std::string_view(number);

    if (_input == nullptr || !_input->focused()) {
        painter.label(painter.font(Typeface::pick(unset() ? 400 : 600, !unset()), Theme::fontBody),
                      _frame,
                      Align::Centre,
                      said,
                      Theme::alpha(unset() ? palette.faint : palette.text, dim));
    }

    Box::paint(painter);
}
}
