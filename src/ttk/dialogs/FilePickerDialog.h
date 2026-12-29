// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_DIALOGS_FILEPICKERDIALOG_H
#define TTK_DIALOGS_FILEPICKERDIALOG_H


#include <utility>

#include "ttk/dialogs/FilePicker.h"
#include "ttk/draw/Glyphs.h"
#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/controls/Button.h"
#include "ttk/toolkit/controls/GlyphButton.h"
#include "ttk/toolkit/controls/TextBox.h"
#include "ttk/toolkit/controls/Toggle.h"
#include "ttk/toolkit/layout/Scroll.h"
#include "ttk/toolkit/overlays/Dialog.h"

namespace ttk {
//! Dialog that presents a \ref FilePicker: a path bar with breadcrumbs, a name field when saving, the listing
//! and the pick button.
//!
//! The dialog does not watch the picker. Its owner shows it when \ref FilePicker::State::open becomes true,
//! calls \ref sync() from \ref FilePicker::changed, and dismisses it when the picker closes.
class FilePickerDialog : public Dialog {
public:
    //! Creates a dialog for `picker`, which must outlive it.
    explicit FilePickerDialog(FilePicker &picker);

    //! Updates the controls from the picker's state.
    //!
    //! Scrolls the listing to the top when the directory changes, puts an offered name in the name field and
    //! focuses it when saving, and asks the root for a new layout only when something the layout depends on
    //! has changed.
    void sync() override;

    //! Called when the dialog is asked to close. Calls \ref FilePicker::dismiss(), then returns false when the
    //! user was typing a path, as the dismissal only ends the typing and the dialog stays up. Returns true
    //! otherwise.
    bool closing() override;

    //! Gives the listing keyboard focus when several paths can be marked, so Ctrl+A reaches it.
    void opened() override;

    //! Places the card as \ref Dialog::arrange() does, then places the dialog's controls inside it.
    void arrange(Typeface &type) override;

    //! Returns \ref Cursor::Pointer over a breadcrumb and \ref Cursor::Default elsewhere.
    [[nodiscard]] Cursor cursor_at(double x, double y) const override;

    //! Handles the motion as \ref Dialog::hover() does, then highlights the breadcrumb under `at`.
    void hover(const Pointer &at) override;

    //! Handles the pointer leaving as \ref Dialog::leave() does, then clears the breadcrumb highlight.
    void leave() override;

    //! Takes a press on a breadcrumb and hands any other press to \ref Dialog::press().
    bool press(const Pointer &at) override;

    //! Lists the directory of the breadcrumb under `at`. The first breadcrumb lists `/`, or the drive list on
    //! Windows. A release anywhere else is handled by \ref Dialog::release().
    void release(const Pointer &at) override;

protected:
    //! Called after the card's children are painted. Paints the title, the breadcrumbs while browsing, the
    //! name label when saving, \ref FilePicker::State::nothing when the listing is empty, and a warning when
    //! saving would replace a file.
    void paint_over(const Painter &painter) override;

private:
    // A framed strip the dialog's own controls sit inside. It is a child rather than
    // something the dialog paints, so that what goes in it is drawn over it, not under.
    class Slab : public Widget {
    public:
        BLRgba32 fill{};
        BLRgba32 edge{};
        double rounding = Theme::radiusSmall;

        void paint(const Painter &painter) override {
            painter.round(_box, rounding, fill);
            painter.outline(_box, rounding, 1.0, edge);
        }
    };

    static std::string said(const FilePicker::State &pick);

    void chose() const;

    void focus_rows() const;

    void paint_crumbs(const Painter &painter);

    static void paint_crumb(const Painter &painter, const BLRect &box, bool lit);

    [[nodiscard]] int crumb_at(double x, double y) const;

    // The directory listing, drawn straight: a folder here may hold thousands.
    class Rows : public Scroll {
    public:
        explicit Rows(FilePickerDialog *dialog) : _sheet(dialog) { _takesPointer = true; }

        static constexpr double ROW = 34.0;

        void arrange(Typeface & /*type*/) override {
            set_reach(static_cast<double>(_sheet->_picker.state().entries.size()) * ROW);
        }

        void paint(const Painter &painter) override {
            const Theme::Palette &palette = Theme::palette();
            const FilePicker::State &pick = _sheet->_picker.state();

            painter.push(_box);

            const double wide = _box.w - (scrollable() ? Theme::lane : 0.0);
            double y = _box.y - offset();

            for (size_t index = 0; index < pick.entries.size(); ++index) {
                const FilePicker::Row &entry = pick.entries[index];
                const BLRect line{_box.x, y, wide, ROW};

                y += ROW;

                if (!painter.needed(line)) {
                    continue;
                }

                // Inset so neighbouring marks stay apart.
                const BLRect lit{line.x, line.y + 1.0, line.w - 6.0, line.h - 2.0};

                if (entry.marked) {
                    painter.round(lit, Theme::radiusSmall - 2.0, palette.accentSoft);
                } else if (std::cmp_equal(index, _over) && entry.refused.empty()) {
                    painter.round(lit, Theme::radiusSmall - 2.0, palette.hover);
                }

                constexpr double side = 15.0 * 1.2;

                Glyphs::draw(painter.context(),
                             entry.directory ? Glyphs::Glyph::FileFolder : Glyphs::Glyph::File,
                             BLPoint{line.x + 10.0, line.y + ((line.h - side) / 2.0)},
                             1.2F,
                             entry.directory ? palette.accent : palette.faint);

                double room = line.w - 70.0;

                if (!entry.refused.empty()) {
                    const BLFont &tiny = painter.font(600, Theme::fontTiny);
                    const double said = painter.width(tiny, entry.refused);

                    painter.label(tiny,
                                  BLRect{line.x + line.w - 16.0 - said, line.y, said, line.h},
                                  Align::Start,
                                  entry.refused,
                                  palette.faint);

                    room -= said;
                }

                painter.label(painter.font(Typeface::pick(entry.marked ? 600 : 400, true), Theme::fontBody),
                              BLRect{line.x + 10.0 + side + 9.0, line.y, room, line.h},
                              Align::Start,
                              entry.name,
                              entry.marked             ? palette.accent
                              : !entry.refused.empty() ? palette.faint
                              : entry.hidden           ? palette.muted
                                                       : palette.text);

                if (entry.marked) {
                    const double tick = Glyphs::span(1.2F);

                    Glyphs::draw(painter.context(),
                                 Glyphs::Glyph::Check,
                                 BLPoint{line.x + line.w - 16.0 - tick, line.y + ((line.h - tick) / 2.0)},
                                 1.2F,
                                 palette.accent);
                } else if (pick.folders && entry.directory) {
                    // Always shown: the only sign a folder can be taken.
                    const double plus = Glyphs::span(1.2F);
                    const bool hot = std::cmp_equal(index, _over) && _onEdge;

                    Glyphs::draw(painter.context(),
                                 Glyphs::Glyph::Plus,
                                 BLPoint{line.x + line.w - 16.0 - plus, line.y + ((line.h - plus) / 2.0)},
                                 1.2F,
                                 Theme::alpha(hot ? palette.accent : palette.faint, hot ? 1.0 : 0.5));
                }
            }

            painter.pop();

            Scroll::paint(painter);
        }

        [[nodiscard]] bool takes_focus() const override { return _sheet->_picker.state().multiple; }

        [[nodiscard]] bool activates() const override { return false; }

        bool key(const Key &pressed) override {
            if (!pressed.ctrl || pressed.code != 'a') {
                return false;
            }

            _sheet->_picker.mark_all();

            return true;
        }

        [[nodiscard]] Cursor cursor_at(const double x, const double y) const override {
            const std::vector<FilePicker::Row> &entries = _sheet->_picker.state().entries;
            const int row = row_at(y);
            const bool refused = row >= 0 && std::cmp_less(row, entries.size())
                                 && !entries[static_cast<size_t>(row)].refused.empty();

            return over_lane(x) || refused ? Cursor::Default : Cursor::Pointer;
        }

        void hover(const Pointer &at) override {
            const int over = over_lane(at.x) ? -1 : row_at(at.y);
            const bool edge = over >= 0 && at.x >= _box.x + _box.w - 44.0;

            if (over != _over || edge != _onEdge) {
                invalidate_row(_over);
                invalidate_row(over);

                _over = over;
                _onEdge = edge;
            }
        }

        void leave() override {
            Widget::leave();

            _over = -1;
        }

        bool press(const Pointer &at) override {
            _scrolling = Scroll::press(at);
            _ctrl = at.ctrl;
            _shift = at.shift;
            _sheet->focus_rows();

            return _scrolling || holds(at.x, at.y);
        }

        void release(const Pointer &at) override {
            Scroll::release(at);

            if (std::exchange(_scrolling, false)) {
                return;
            }

            const FilePicker::State &pick = _sheet->_picker.state();
            const int row = row_at(at.y);

            if (row < 0 || std::cmp_greater_equal(row, pick.entries.size())) {
                return;
            }

            const FilePicker::Row entry = pick.entries[static_cast<size_t>(row)];

            // The row enters, its edge takes: one click cannot mean both.
            if (pick.folders && entry.directory && at.x >= _box.x + _box.w - 44.0) {
                _sheet->_picker.click(row, true, false);

                return;
            }

            if (entry.directory && !(pick.folders && pick.multiple && (_ctrl || _shift))) {
                _sheet->_picker.go(entry.path);
            } else if (pick.saving) {
                _sheet->_named->set_text(entry.name);
                _sheet->_picker.named(entry.name);
            } else {
                _sheet->_picker.click(row, _ctrl, _shift);
            }
        }

    private:
        void invalidate_row(const int row) const {
            if (row >= 0) {
                invalidate(BLRect{_box.x, _box.y - offset() + (row * ROW), _box.w, ROW}, _box);
            }
        }

        [[nodiscard]] int row_at(const double y) const {
            const int row = static_cast<int>((y - _box.y + offset()) / ROW);

            return row >= 0 ? row : -1;
        }

        [[nodiscard]] bool over_lane(const double x) const {
            return scrollable() && x >= _box.x + _box.w - Theme::lane;
        }

        FilePickerDialog *_sheet;

        int _over = -1;
        bool _onEdge = false;

        // The press went to the bar or the track, so the release is not a click.
        bool _scrolling = false;
        // A release carries no keys, so those held at the press are kept for it.
        bool _ctrl = false;
        bool _shift = false;
    };

    FilePicker &_picker;

    Slab *_whereSlab = nullptr;
    Slab *_nameSlab = nullptr;
    Slab *_listSlab = nullptr;

    GlyphButton *_shut = nullptr;
    GlyphButton *_up = nullptr;
    GlyphButton *_typer = nullptr;
    TextBox *_typed = nullptr;
    TextBox *_named = nullptr;
    Rows *_rows = nullptr;
    Toggle *_hidden = nullptr;
    Toggle *_option = nullptr;
    Button *_use = nullptr;

    BLRect _where{};
    BLRect _crumbs{};
    BLRect _naming{};
    BLRect _panel{};

    std::vector<BLRect> _crumbBoxes;

    int _overCrumb = -2;

    // The directory the list is showing, so only a change to it moves the view.
    std::string _shownPath;

    int _seeded = 0;

    // What the layout is worked out from, so a sync only lays out on a real change.
    struct Shape {
        std::string path;
        std::string option;
        std::string use;
        bool editing = false;
        bool drives = false;
        bool saving = false;
        bool options = false;
        size_t rows = 0;

        bool operator==(const Shape &) const = default;
    };

    Shape _shape;

    // Rows drawn as marked, since moving the only mark leaves the layout as it was.
    std::vector<size_t> _shownMarks;
};
}


#endif //TTK_DIALOGS_FILEPICKERDIALOG_H
