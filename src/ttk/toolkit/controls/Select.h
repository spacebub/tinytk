// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_CONTROLS_SELECT_H
#define TTK_CONTROLS_SELECT_H


#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "ttk/draw/Anim.h"
#include "ttk/toolkit/controls/Label.h"
#include "ttk/toolkit/controls/TextBox.h"
#include "ttk/toolkit/layout/Box.h"

namespace ttk {
//! Drop-down that picks one option from a list of strings.
//!
//! The control is a column holding an optional caption above a field of \ref Theme::control height. Only the
//! field takes the pointer. A click on it opens the option list on the root's popup layer, below the field
//! when it fits in the window and above it otherwise. The list shows up to 9 rows and scrolls beyond that.
//!
//! Picking an option does not change \ref current() by itself. It reports the index through the `selected`
//! callback, and the owner calls \ref set_current() to accept it.
//!
//! An \ref editable() select also takes typed text. The field left of the chevron is then a text input, and
//! only a click on the chevron opens the list. A \ref manual() select shows the input only once the user asks
//! for it from the list.
class Select : public Box {
public:
    //! A heading row of the open list.
    struct Heading {
        //! Index of the option the heading is drawn in front of.
        int before = 0;
        //! Text of the heading, drawn upper cased.
        std::string text;
    };

    //! Creates a select with the caption `label`, hidden when empty, that reports picks to `selected`.
    //!
    //! `selected` is called with the index of the option picked from the list or stepped to with the arrow
    //! keys, or with -1 for the placeholder row of a \ref clearable() select. A picked option closes the list
    //! before `selected` is called.
    Select(std::string label, std::function<void(int)> selected);

    //! Sets the options shown in the list and repaints the field.
    //!
    //! \ref current() is kept as is, and an index out of range shows the placeholder. A list already open
    //! keeps the options it was opened with.
    void set_options(const std::vector<std::string> &options);
    //! As above, taking `options` over instead of copying them when they differ.
    void set_options(std::vector<std::string> &&options);

    //! Sets a short tag drawn at the right of each option, matched to the options by index.
    //!
    //! An option with no entry, because `badges` is shorter than the options, or with an empty string has no
    //! badge. The badge of \ref current() is also drawn in the field.
    void set_badges(const std::vector<std::string> &badges);
    //! As above, taking `badges` over instead of copying them when they differ.
    void set_badges(std::vector<std::string> &&badges);

    //! Sets which options cannot be picked, matched to the options by index.
    //!
    //! A disabled option is drawn faint, in the list and in the field. In the list it takes no hover tint
    //! and ignores a click, and the arrow keys step over it. \ref set_current() still accepts it. An option
    //! with no entry, because `disabled` is shorter than the options, can be picked. The placeholder row of a
    //! \ref clearable() select is never disabled. A list already open keeps the flags it was opened with.
    void set_disabled(std::vector<bool> disabled);

    //! Sets the headings of the open list, ordered by \ref Heading::before.
    //!
    //! A heading is a small faint row in front of the option at its index. It cannot be picked, takes no hover
    //! tint and ignores a click. Option indexes, \ref current() and the arrow keys do not count it, but the
    //! 9 row limit of the list does. The field never shows a heading, and one past the last option is not
    //! shown. A list already open keeps the headings it was opened with.
    void set_headings(std::vector<Heading> headings);

    //! Sets the index of the option shown in the field without calling the `selected` callback.
    //!
    //! A negative or out of range `index` shows the placeholder.
    void set_current(int index);

    //! Returns the index of the option shown in the field, -1 when none was set.
    [[nodiscard]] int current() const { return _current; }

    //! Sets the text shown in the field while no option is current, `(Default)` unless set, and returns this.
    Select *placeholder(std::string_view text);

    //! Sets whether the list starts with the placeholder as a row of its own, and returns this.
    //!
    //! Picking that row, or stepping up to it with the arrow keys, calls the `selected` callback with -1.
    //! Takes effect the next time the list opens.
    Select *clearable(bool value = true);

    //! Sets \ref Widget::hint to `text` and returns this.
    Select *tooltip(std::string_view text);

    //! Makes the field left of the chevron a text input that reports every edit to `typed`, and returns this.
    //!
    //! Like a pick, typing changes nothing by itself: the owner accepts the text with \ref set_current() or
    //! \ref set_text(). The select leaves the input alone while it has focus, and shows what the owner accepted
    //! once focus leaves it. A click into the input selects its text. Call it once
    //! per select.
    Select *editable(std::function<void(const std::string &)> typed);

    //! Sets the text an \ref editable() select shows while no option is current. Empty shows the placeholder.
    void set_text(std::string_view text);

    //! Hides the input of an \ref editable() select behind a row named `row`, pinned below the rows of the open
    //! list, and returns this. `tag` marks a typed value in the field.
    //!
    //! The field then looks and acts as a plain select. Picking the row shows the input with its text selected
    //! and gives it focus, and calls no `selected`. Edits go to `typed` as before. The owner calls
    //! \ref set_manual() to keep a typed value, and the input hides again when focus leaves it while manual is
    //! off. The row takes no arrow key and does not count for the 9 row limit. Call it once per select.
    Select *manual(std::string row, std::string tag);

    //! Tells a \ref manual() select whether the value shown is typed. While it is, the input stays shown, the
    //! field is outlined in the warning colour, and the tag is drawn in place of the badge.
    void set_manual(bool value);

    //! Tests whether the value shown is typed, as set by \ref set_manual().
    [[nodiscard]] bool manual() const { return _manual; }

    //! Tells the select whether it must have a value. A required field that shows nothing has its outline in
    //! the warning colour, and its placeholder too unless the select is editable.
    void set_required(bool value);

    //! Makes the field \ref Theme::controlSmall tall and as wide as what it shows, up to `most` pixels, and
    //! returns this.
    //!
    //! A change to what the field shows lays the window out again. The open list is as wide as its widest row,
    //! up to `most`, and never narrower than the field. Meant for a plain select with no caption, not an
    //! editable or manual one. Call it once per select.
    Select *compact(double most);

    //! Tests whether the option list is open.
    [[nodiscard]] bool open() const { return _list != nullptr; }

    //! Closes the option list and releases the root's dismiss handler. Does nothing when the list is not open.
    void close();

    //! Lays out the caption and the field, and records the field's box for painting and hit testing.
    void arrange(Typeface &type) override;

    //! Returns \ref Widget::fixedWidth when it is set, the width of what the field shows for a \ref compact()
    //! select, otherwise the column's width raised to 200 pixels.
    double natural_width(Typeface &type) override;

    //! Paints the field with the current option or the placeholder, its badge and a chevron that turns while
    //! the list is open, then the caption.
    void paint(const Painter &painter) override;

    //! Takes the press when the select is enabled.
    bool press(const Pointer &at) override;

    //! Opens the list, or closes it when it is open, when `at` is still inside the box.
    //!
    //! Opening does nothing when there are no options or the select is not attached to a root.
    void release(const Pointer &at) override;

    //! Called when the pointer moves onto the field. Starts the hover tint.
    void enter() override;

    //! Called when the pointer moves off the field. Fades the hover tint.
    void leave() override;

    //! Handles Return and Space, which open or close the list, and Down and Up, which call the `selected`
    //! callback with the next or previous index that is not disabled. An out of range current steps from the
    //! nearer end. Returns false for other keys and when no enabled index is left in that direction. The top
    //! end of a \ref clearable() select is the placeholder row.
    bool key(const Key &pressed) override;

    //! Steps the hover and chevron animations and returns whether either is still running.
    bool advance(double now) override;

    //! Returns this select when `[x, y]` is inside the field and the select is visible and enabled, otherwise
    //! null. The caption does not take the pointer. The input of an \ref editable() select takes the field
    //! left of the chevron while it is shown.
    Widget *at(double x, double y) override;

private:
    void show();

    [[nodiscard]] std::string_view shown() const;

    // The badge drawn in the field: the tag of a typed value, otherwise the badge of the current option.
    [[nodiscard]] std::string_view field_badge() const;

    // How wide a compact select wants to be, and how wide its open list.
    [[nodiscard]] double fit(Typeface &type) const;
    [[nodiscard]] double list_width(Typeface &type) const;

    // Lays the window out again when a compact select no longer fits what it shows.
    void refit();

    // Puts the shown text in the input, and hides the input of a manual select with manual off, unless the
    // user is typing in it.
    void reshow();

    Label *_caption = nullptr;
    TextBox *_input = nullptr;

    BLRect _frame{};

    std::vector<std::string> _options;
    std::vector<std::string> _badges;
    std::vector<bool> _disabled;
    std::vector<Heading> _headings;

    std::string _placeholder = "(Default)";
    std::string _text;
    std::string _foot;
    std::string _tag;

    int _current = -1;
    // The widest a compact select grows, zero for one that is not compact.
    double _most = 0.0;
    bool _clearable = false;
    bool _manual = false;
    bool _required = false;

    std::function<void(int)> _selected;

    // Owned by the popup layer while it is up.
    Widget *_list = nullptr;

    Anim::Tween _lit;
    Anim::Tween _turn;
};
}


#endif //TTK_CONTROLS_SELECT_H
