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
#include <limits>
#include <utility>

#include "ttk/draw/Glyphs.h"
#include "ttk/draw/Typeface.h"
#include "ttk/system/Text.h"
#include "ttk/toolkit/Root.h"
#include "ttk/toolkit/controls/Label.h"
#include "ttk/toolkit/controls/Select.h"
#include "ttk/toolkit/layout/Box.h"
#include "ttk/toolkit/layout/Scroll.h"

namespace ttk {
namespace {

constexpr double ROW = 32.0;
constexpr int SHOWN = 9;

// The chevron end of the field, which opens the list of an editable select.
constexpr double CHEVRON = 32.0;

constexpr int NONE = std::numeric_limits<int>::min();
// What a pick of the foot row of a manual select reports.
constexpr int FOOT = std::numeric_limits<int>::max();

bool disabled_at(const std::vector<bool> &disabled, const int at) {
    return at >= 0 && std::cmp_less(at, disabled.size()) && disabled[static_cast<size_t>(at)];
}

}


Select::Select(std::string label, std::function<void(int)> selected)
    : Box(Flow::Column), _selected(std::move(selected)) {
    spacing(6.0);

    minWidth = 200.0;

    _takesPointer = true;
    cursor = Cursor::Pointer;

    _caption = append(std::make_unique<Label>(std::move(label)));
    _caption->section();
    _caption->set_visible(!_caption->text().empty());

    Box *field = append(std::make_unique<Box>(Flow::Row));

    field->fixedHeight = Theme::control;
    field->pad(12.0, 0.0, CHEVRON, 0.0)->cross(Place::Centre);
}

namespace {

// The rows of an open Select, on the popup layer.
class Options : public Widget {
public:
    Options(std::vector<std::string> options,
            std::vector<std::string> badges,
            std::vector<bool> disabled,
            const std::vector<Select::Heading> &headings,
            std::string placeholder,
            std::string foot,
            const int current,
            const bool clearable,
            std::function<void(int)> chose)
        : _options(std::move(options)),
          _badges(std::move(badges)),
          _disabled(std::move(disabled)),
          _placeholder(std::move(placeholder)),
          _foot(std::move(foot)),
          _current(current),
          _clearable(clearable),
          _chose(std::move(chose)) {
        _takesPointer = true;
        cursor = Cursor::Pointer;

        _scroll = append(std::make_unique<Scroll>());

        if (!headings.empty()) {
            map_rows(headings);
        }
    }

    // The select keeps focus and drives the list from the keyboard.
    [[nodiscard]] bool takes_focus() const override { return false; }

    // Opens on the picked option.
    void settle() const {
        const auto found = std::ranges::find(_rows, _current);
        const int row =
                found == _rows.end() ? _current + (_clearable ? 1 : 0) : static_cast<int>(found - _rows.begin());

        _scroll->scroll_to((row * ROW) - _scroll->box().h + ROW);
    }

    void arrange(Typeface &type) override {
        _scroll->place(BLRect{_box.x + 5.0, _box.y + 5.0, _box.w - 10.0, _box.h - 10.0 - foot_height()}, type);
        _scroll->set_reach(static_cast<double>(rows()) * ROW);
    }

    void paint(const Painter &painter) override {
        const Theme::Palette &palette = Theme::palette();

        painter.round(_box, Theme::radiusSmall, palette.raised);
        painter.outline(_box, Theme::radiusSmall, 1.0, palette.borderStrong);

        painter.push(_scroll->box());

        const double top = _box.y + 5.0 - _scroll->offset();

        for (size_t row = 0; row < rows(); ++row) {
            const BLRect line{_box.x + 5.0,
                              top + (static_cast<double>(row) * ROW),
                              _box.w - 10.0 - (_scroll->scrollable() ? Theme::lane : 0.0),
                              ROW};

            if (!painter.needed(line)) {
                continue;
            }

            const int at = option_at(row);

            if (at < -1) {
                const BLFont &small = painter.font(600, Theme::fontTiny);
                const std::string &heading = painter.type().elide(
                        small, _headings[static_cast<size_t>(-2 - at)], static_cast<float>(line.w - 20.0), 0.9F);

                painter.tracked(small,
                                BLPoint{line.x + 10.0, painter.baseline(small, line) - small.metrics().ascent + 4.0},
                                heading,
                                palette.faint,
                                0.9);

                continue;
            }

            const bool picked = at == _current;
            const bool disabled = disabled_at(_disabled, at);
            const bool lit = picked && !disabled;
            const std::string &option = at < 0 ? _placeholder : _options[static_cast<size_t>(at)];

            if (lit) {
                painter.round(line, Theme::radiusSmall, palette.accentSoft);
            } else if (at == _over && !disabled) {
                painter.round(line, Theme::radiusSmall, palette.hover);
            }

            const std::string_view badge = at >= 0 && std::cmp_less(at, _badges.size())
                                                   ? std::string_view(_badges[static_cast<size_t>(at)])
                                                   : std::string_view();

            double room = line.w - 20.0;

            if (!badge.empty()) {
                const BLFont &small = painter.font(600, Theme::fontTiny);
                const double taken = painter.width(small, badge);

                painter.label(small,
                              BLRect{line.x + line.w - 10.0 - taken, line.y, taken + 2.0, line.h},
                              Align::Start,
                              badge,
                              lit ? palette.accent : palette.faint);

                room -= taken + 10.0;
            }

            painter.label(painter.font(lit ? 600 : 400, Theme::fontBody),
                          BLRect{line.x + 10.0, line.y, room, line.h},
                          Align::Start,
                          option,
                          lit                   ? palette.accent
                          : disabled || at < 0 ? palette.faint
                                               : palette.text);
        }

        painter.pop();

        if (!_foot.empty()) {
            const BLRect line{_box.x + 5.0, foot_top() + 2.0, _box.w - 10.0, ROW - 2.0};
            constexpr float weight = 1.0F;
            const double side = Glyphs::span(weight);

            if (_over == FOOT) {
                painter.round(line, Theme::radiusSmall, palette.hover);
            }

            painter.fill(BLRect{_box.x + 1.0, foot_top(), _box.w - 2.0, 1.0}, palette.border);
            Glyphs::draw(painter.context(),
                         Glyphs::Glyph::Edit,
                         BLPoint{line.x + 10.0, line.y + ((line.h - side) / 2.0)},
                         weight,
                         palette.muted);
            painter.label(painter.font(400, Theme::fontBody),
                          BLRect{line.x + 18.0 + side, line.y, line.w - 28.0 - side, line.h},
                          Align::Start,
                          _foot,
                          palette.muted);
        }

        // The bar, which the scroller draws over its own box.
        _scroll->paint(painter);
    }

    bool wheel(const double steps, const Pointer &at) override { return _scroll->wheel(steps, at); }

    void hover(const Pointer &at) override {
        const int over = option_under(at.y);

        if (over != _over) {
            invalidate(option_box(_over), _box);
            invalidate(option_box(over), _box);

            _over = over;
        }
    }

    void leave() override {
        Widget::leave();

        _over = NONE;
    }

    // The rows are drawn by this, not by the scroller, so the list answers the
    // pointer itself. The scroller only wants its lane.
    Widget *at(const double x, const double y) override {
        if (!visible() || !holds(x, y)) {
            return nullptr;
        }

        return _scroll->scrollable() && x >= _box.x + _box.w - 5.0 - Theme::lane && y < foot_top()
                       ? static_cast<Widget *>(_scroll)
                       : this;
    }

    bool press(const Pointer &at) override { return holds(at.x, at.y) && at.x < _box.x + _box.w - Theme::lane; }

    [[nodiscard]] Cursor cursor_at(double /*x*/, const double y) const override {
        const int option = option_under(y);

        return option != NONE && unpicked(option) ? Cursor::Default : cursor;
    }

    void release(const Pointer &at) override {
        const int option = option_under(at.y);

        if (unpicked(option) || !_chose) {
            return;
        }

        // Copied out: choosing closes the list, which frees the callable.
        const std::function<void(int)> fire = _chose;

        fire(option);
    }

    // How tall the whole list wants to be.
    [[nodiscard]] double height() const {
        const int shown = std::min(static_cast<int>(rows()), SHOWN);

        return std::max(44.0, (shown * ROW) + 10.0 + foot_height());
    }

private:
    // Rows are counted unless headings are mixed in. Then each row holds its option, -1 for the placeholder
    // and -2 - n for heading n.
    void map_rows(const std::vector<Select::Heading> &headings) {
        if (_clearable) {
            _rows.push_back(-1);
        }

        auto next = headings.begin();

        for (int at = 0; std::cmp_less(at, _options.size()); ++at) {
            for (; next != headings.end() && next->before <= at; ++next) {
                _rows.push_back(-2 - static_cast<int>(_headings.size()));
                _headings.push_back(Text::upper(next->text));
            }

            _rows.push_back(at);
        }
    }

    [[nodiscard]] size_t rows() const { return _rows.empty() ? _options.size() + (_clearable ? 1 : 0) : _rows.size(); }

    [[nodiscard]] int option_at(const size_t row) const {
        return _rows.empty() ? static_cast<int>(row) - (_clearable ? 1 : 0) : _rows[row];
    }

    [[nodiscard]] bool unpicked(const int option) const { return option < -1 || disabled_at(_disabled, option); }

    [[nodiscard]] int row_at(const double y) const {
        const double top = _box.y + 5.0 - _scroll->offset();
        const int row = static_cast<int>((y - top) / ROW);

        return row >= 0 && std::cmp_less(row, rows()) ? row : -1;
    }

    // The option under `y`, FOOT for the foot row, below -1 for a heading, or NONE.
    [[nodiscard]] int option_under(const double y) const {
        if (!_foot.empty() && y >= foot_top()) {
            return FOOT;
        }

        const int row = row_at(y);

        return row < 0 ? NONE : option_at(static_cast<size_t>(row));
    }

    // The strip the row of `option` lies in, empty for NONE.
    [[nodiscard]] BLRect option_box(const int option) const {
        if (option == NONE) {
            return {};
        }

        if (option == FOOT) {
            return BLRect{_box.x, foot_top(), _box.w, foot_height()};
        }

        const auto row = _rows.empty() ? option + (_clearable ? 1 : 0)
                                       : static_cast<int>(std::ranges::find(_rows, option) - _rows.begin());

        return BLRect{_box.x, _box.y + 5.0 - _scroll->offset() + (row * ROW), _box.w, ROW};
    }

    [[nodiscard]] double foot_height() const { return _foot.empty() ? 0.0 : ROW; }

    [[nodiscard]] double foot_top() const { return _scroll->box().y + _scroll->box().h; }

    std::vector<std::string> _options;
    std::vector<std::string> _badges;
    std::vector<bool> _disabled;
    std::vector<int> _rows;
    std::vector<std::string> _headings;
    std::string _placeholder;
    std::string _foot;

    int _current = -1;
    int _over = NONE;
    bool _clearable = false;

    std::function<void(int)> _chose;

    Scroll *_scroll = nullptr;
};

}

void Select::set_options(const std::vector<std::string> &options) {
    if (_options == options) {
        return;
    }

    _options = options;

    reshow();
    invalidate();
    refit();
}

void Select::set_options(std::vector<std::string> &&options) {
    if (_options == options) {
        return;
    }

    _options = std::move(options);

    reshow();
    invalidate();
    refit();
}

void Select::set_badges(const std::vector<std::string> &badges) {
    if (_badges == badges) {
        return;
    }

    _badges = badges;

    invalidate();
    refit();
}

void Select::set_badges(std::vector<std::string> &&badges) {
    if (_badges == badges) {
        return;
    }

    _badges = std::move(badges);

    invalidate();
    refit();
}

void Select::set_disabled(std::vector<bool> disabled) {
    if (_disabled == disabled) {
        return;
    }

    _disabled = std::move(disabled);

    invalidate();
}

void Select::set_headings(std::vector<Heading> headings) {
    _headings = std::move(headings);
}

void Select::set_current(const int index) {
    if (_current == index) {
        return;
    }

    _current = index;

    reshow();
    invalidate();
    refit();
}

Select *Select::placeholder(const std::string_view text) {
    _placeholder = text;

    if (_input != nullptr) {
        _input->placeholder(text);
    }

    return this;
}

Select *Select::compact(const double most) {
    _most = most;
    minWidth = 0.0;
    children().back()->fixedHeight = Theme::controlSmall;

    return this;
}

Select *Select::clearable(const bool value) {
    _clearable = value;

    return this;
}

Select *Select::tooltip(const std::string_view text) {
    hint = text;

    return this;
}

Select *Select::editable(std::function<void(const std::string &)> typed) {
    _input = static_cast<Box *>(children().back().get())->append(std::make_unique<TextBox>(std::move(typed)));
    _input->select_on_focus()->stretch = 1.0;
    _input->unfocused = [this] { reshow(); };
    _input->placeholder(_placeholder);
    _input->accepted = [this] { root()->focus(this); };

    reshow();

    return this;
}

Select *Select::manual(std::string row, std::string tag) {
    _foot = std::move(row);
    _tag = std::move(tag);

    reshow();

    return this;
}

void Select::set_required(const bool value) {
    if (_required != value) {
        _required = value;

        invalidate();
    }
}

void Select::set_manual(const bool value) {
    if (_manual == value) {
        return;
    }

    _manual = value;

    reshow();
    invalidate();
    refit();
}

void Select::set_text(const std::string_view text) {
    if (_text == text) {
        return;
    }

    _text = text;

    reshow();
    refit();
}

std::string_view Select::shown() const {
    return _current >= 0 && std::cmp_less(_current, _options.size())
                   ? std::string_view(_options[static_cast<size_t>(_current)])
                   : std::string_view(_text);
}

void Select::reshow() {
    if (_input != nullptr && !_input->focused()) {
        _input->set_text(shown());
        _input->set_visible(_foot.empty() || _manual);
    }
}

std::string_view Select::field_badge() const {
    if (_manual) {
        return _tag;
    }

    return _current >= 0 && std::cmp_less(_current, _badges.size())
                   ? std::string_view(_badges[static_cast<size_t>(_current)])
                   : std::string_view();
}

double Select::fit(Typeface &type) const {
    const std::string_view text = shown();
    const std::string_view tag = field_badge();
    double wide = 12.0 + type.width(type.at(400, Theme::fontBody), text.empty() ? _placeholder : text) + CHEVRON;

    if (!tag.empty()) {
        wide += type.width(type.at(600, Theme::fontTiny), tag) + 8.0;
    }

    return std::min(_most, std::ceil(wide));
}

double Select::list_width(Typeface &type) const {
    const BLFont &font = type.at(600, Theme::fontBody);
    const BLFont &small = type.at(600, Theme::fontTiny);
    double widest = _clearable ? type.width(font, _placeholder) : 0.0;

    for (size_t at = 0; at < _options.size(); ++at) {
        double row = type.width(font, _options[at]);

        if (at < _badges.size() && !_badges[at].empty()) {
            row += type.width(small, _badges[at]) + 10.0;
        }

        widest = std::max(widest, row);
    }

    // The pad of the list, the pad of a row, and the scroll lane once the list scrolls.
    const bool scrolls = _options.size() + _headings.size() + (_clearable ? 1 : 0) > static_cast<size_t>(SHOWN);

    return std::min(_most, std::ceil(widest + 10.0 + 20.0 + (scrolls ? Theme::lane : 0.0)));
}

void Select::refit() {
    // A resize dismisses the open list, so an arrow key through it waits for the close to refit.
    if (_most > 0.0 && !open() && root() != nullptr && fit(root()->type()) != _box.w) {
        rearrange();
    }
}

double Select::natural_width(Typeface &type) {
    if (fixedWidth >= 0.0) {
        return fixedWidth;
    }

    return _most > 0.0 ? fit(type) : std::max(200.0, Box::natural_width(type));
}

void Select::arrange(Typeface &type) {
    const double tag = _tag.empty() ? 0.0 : type.width(type.at(600, Theme::fontTiny), _tag) + 16.0;

    static_cast<Box *>(children().back().get())->pad(12.0, 0.0, CHEVRON + tag, 0.0);
    Box::arrange(type);

    _frame = children().back()->box();
    _frame.h = children().back()->fixedHeight;
}

void Select::show() {
    if (_list != nullptr || root() == nullptr || (_options.empty() && _foot.empty())) {
        return;
    }

    const auto chose = [this](const int index) {
        close();

        if (index == FOOT) {
            _input->set_visible(true);
            root()->focus(_input);
        } else if (_selected) {
            _selected(index);
        }
    };
    auto made = std::make_unique<Options>(_options,
                                          _badges,
                                          _disabled,
                                          _headings,
                                          _placeholder,
                                          _foot,
                                          // A typed value is no row of the list, the placeholder row least of all.
                                          _current < 0 && (_manual || !_text.empty()) ? NONE : _current,
                                          _clearable,
                                          chose);

    const Options *raw = made.get();
    const double tall = raw->height();
    const bool below = _frame.y + _frame.h + 4.0 + tall <= root()->height();

    _list = root()->layer(Root::POPUPS)->add(std::move(made));

    const double wide = _most > 0.0 ? std::max(_frame.w, list_width(root()->type())) : _frame.w;
    const double left = std::clamp(_frame.x, 0.0, std::max(0.0, root()->width() - wide));

    _list->place(BLRect{left, below ? _frame.y + _frame.h + 4.0 : _frame.y - tall - 4.0, wide, tall}, root()->type());

    raw->settle();

    root()->set_dismiss([this] { close(); }, this);

    _turn.run(180.0F, now(), 0.16, Anim::Curve::CubicOut);

    wake();
    invalidate();
    _list->invalidate();
}

void Select::close() {
    if (_list == nullptr || root() == nullptr) {
        return;
    }

    const BLRect was = _list->box();

    root()->layer(Root::POPUPS)->erase(_list);

    _list = nullptr;

    root()->set_dismiss(nullptr);
    root()->damage(was);

    _turn.run(0.0F, now(), 0.16, Anim::Curve::CubicOut);

    wake();
    invalidate();
    refit();
}

Widget *Select::at(const double x, const double y) {
    if (!visible() || !enabled() || x < _frame.x || x >= _frame.x + _frame.w || y < _frame.y
        || y >= _frame.y + _frame.h) {
        return nullptr;
    }

    return _input != nullptr && _input->visible() && x < _frame.x + _frame.w - CHEVRON ? static_cast<Widget *>(_input)
                                                                                       : this;
}

bool Select::press(const Pointer & /*at*/) {
    // Out of the input, so a pick shows at once.
    if (_input != nullptr && root() != nullptr) {
        root()->focus(this);
    }

    return enabled();
}

void Select::release(const Pointer &at) {
    if (!holds(at.x, at.y)) {
        return;
    }

    if (_list == nullptr) {
        show();
    } else {
        close();
    }
}

void Select::enter() {
    Widget::enter();

    _lit.toward(1.0F, now(), 0.11, Anim::Curve::CubicOut);
    wake();
}

void Select::leave() {
    Widget::leave();

    _lit.toward(0.0F, now(), 0.11, Anim::Curve::CubicOut);
    wake();
}

bool Select::key(const Key &pressed) {
    if (pressed.code == Code::Return || pressed.code == Code::Space) {
        release(Pointer{.x = _frame.x + 1.0, .y = _frame.y + 1.0});

        return true;
    }

    int step = 0;

    if (pressed.code == Code::Down) {
        step = 1;
    } else if (pressed.code == Code::Up) {
        step = -1;
    } else {
        return false;
    }

    const int lowest = _clearable ? -1 : 0;
    int next = std::clamp(_current, -1, static_cast<int>(_options.size())) + step;

    while (next >= lowest && std::cmp_less(next, _options.size()) && disabled_at(_disabled, next)) {
        next += step;
    }

    if (next < lowest || !std::cmp_less(next, _options.size())) {
        return false;
    }

    // An arrow typed in the input steps the list, which shows once the input lets go.
    if (_input != nullptr && _input->focused()) {
        root()->focus(this);
    }

    if (_selected) {
        _selected(next);
    }

    return true;
}

bool Select::advance(const double now) {
    _lit.advance(now);
    _turn.advance(now);

    invalidate();

    return _lit.live() || _turn.live();
}

void Select::paint(const Painter &painter) {
    const Theme::Palette &palette = Theme::palette();
    const double lit = _lit.value();
    const double dim = enabled() ? 1.0 : 0.45;

    const bool missing = _required && shown().empty();

    painter.round(_frame, Theme::radiusSmall, Theme::alpha(pressed() ? palette.sunken : palette.field, dim));

    if (lit > 0.0 && !pressed()) {
        painter.round(_frame, Theme::radiusSmall, Theme::alpha(palette.hover, lit * dim));
    }

    painter.outline(_frame,
                    Theme::radiusSmall,
                    1.0,
                    Theme::alpha(open() || (_input != nullptr && _input->focused()) ? palette.accent
                                 : _manual || missing ? palette.warning
                                                      : Theme::mix(palette.border, palette.borderStrong, lit),
                                 dim));

    const std::string_view badge = field_badge();

    double room = _frame.w - 12.0 - CHEVRON;

    if (!badge.empty()) {
        const BLFont &small = painter.font(600, Theme::fontTiny);
        const double taken = painter.width(small, badge);

        painter.label(small,
                      BLRect{_frame.x + _frame.w - CHEVRON - taken - 8.0, _frame.y, taken + 2.0, _frame.h},
                      Align::Start,
                      badge,
                      Theme::alpha(_manual ? palette.warning : palette.faint, dim));

        room -= taken + 8.0;
    }

    if (_input == nullptr || !_input->visible()) {
        const std::string_view text = shown();

        painter.label(painter.font(400, Theme::fontBody),
                      BLRect{_frame.x + 12.0, _frame.y, room, _frame.h},
                      Align::Start,
                      text.empty() ? std::string_view(_placeholder) : text,
                      Theme::alpha(missing                                            ? palette.warning
                                   : text.empty() || disabled_at(_disabled, _current) ? palette.faint
                                                                                      : palette.text,
                                   dim));
    }

    constexpr float weight = 1.0F;
    const double side = Glyphs::span(weight);

    Glyphs::draw(painter.context(),
                 Glyphs::Glyph::Chevron,
                 BLPoint{_frame.x + _frame.w - 12.0 - side, _frame.y + ((_frame.h - side) / 2.0)},
                 weight,
                 Theme::alpha(open() ? palette.accent : palette.faint, dim),
                 _turn.value());

    Box::paint(painter);
}
}
