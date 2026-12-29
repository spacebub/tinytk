// SPDX-License-Identifier: GPL-3.0-or-later
/*
 * Part of tinytk
 *
 * Copyright (c) 2026
 * Authors:
 *	spacebub <spacebubs@proton.me>
 */
#ifndef TTK_TOOLKIT_WIDGET_H
#define TTK_TOOLKIT_WIDGET_H


#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <blend2d/blend2d.h>

#include "ttk/draw/Typeface.h"
#include "ttk/toolkit/Event.h"
#include "ttk/toolkit/Painter.h"

namespace ttk {
class Root;

//! Base class of everything drawn in a window.
//!
//! Widgets form a tree owned from the top by a \ref Root. Every widget has a box in window coordinates, set
//! by its parent through \ref place(), and both hit testing and damage are tested against such boxes. Layout
//! runs top down: a parent asks each child for \ref wanted_width() and \ref wanted_height(), then places it.
//!
//! A plain `Widget` is a container that stacks all of its children on its own box and lets the pointer
//! through to them. Controls and layouts subclass it and override the virtual methods they need.
class Widget {
public:
    //! Owning pointer to a widget.
    using Ptr = std::unique_ptr<Widget>;

    Widget();
    virtual ~Widget() = default;

    Widget(const Widget &) = delete;
    Widget &operator=(const Widget &) = delete;
    Widget(Widget &&) = delete;
    Widget &operator=(Widget &&) = delete;

    //! \name Tree
    //! \{

    //! Appends `child` as the last child, attaches it to this widget's root and returns it.
    Widget *add(Ptr child);

    //! Appends `child` as the last child and returns it as its own type.
    template <typename Kind>
    Kind *append(std::unique_ptr<Kind> child) {
        Kind *raw = child.get();

        add(std::move(child));

        return raw;
    }

    //! Destroys all children.
    void clear();

    //! Destroys `child` and everything under it. Does nothing when `child` is not a direct child.
    void erase(const Widget *child);

    //! Returns the children in paint order, the last one painted on top.
    [[nodiscard]] const std::vector<Ptr> &children() const { return _children; }

    //! Returns the parent, or null for a widget that was not added to one.
    [[nodiscard]] Widget *parent() const { return _parent; }

    //! Returns the root the widget is attached to, or null while it is not in a window's tree.
    [[nodiscard]] Root *root() const { return _root; }

    //! \}

    //! \name Geometry
    //! \{

    //! Returns the box last given to \ref place(), in window coordinates.
    [[nodiscard]] const BLRect &box() const { return _box; }

    //! Sets the box to `box`, then calls \ref moved() and \ref arrange().
    void place(const BLRect &box, Typeface &type);

    //! Returns the width the widget would like when left to size itself.
    //!
    //! Returns \ref fixedWidth when it is set. The default implementation returns the widest of the visible
    //! children.
    virtual double natural_width(Typeface &type);

    //! Returns the height the widget needs when given `width` across.
    //!
    //! Returns \ref fixedHeight when it is set. The default implementation returns the tallest of the visible
    //! children at `width`.
    virtual double natural_height(Typeface &type, double width);

    //! Places the children inside the current box.
    //!
    //! The default implementation gives every child the widget's own box. During a \ref Root::reflow() it leaves out
    //! the hidden ones, since showing one asks for a layout of its own.
    virtual void arrange(Typeface &type);

    //! \}

    //! \name State
    //! \{

    //! Tests whether the widget is shown. A hidden widget is neither painted, hit tested nor laid out.
    [[nodiscard]] bool visible() const { return _visible; }

    //! Shows or hides the widget and asks the root for a new layout.
    void set_visible(bool value);

    //! Tests whether the widget accepts input. A disabled widget is skipped by \ref at().
    [[nodiscard]] bool enabled() const { return _enabled; }

    //! Enables or disables the widget and repaints it.
    void set_enabled(bool value);

    //! Tests whether the pointer is over this widget itself, as reported by \ref enter() and \ref leave().
    [[nodiscard]] bool hovered() const { return _hovered; }

    //! Tests whether the widget under the pointer is this widget or one of its descendants.
    [[nodiscard]] bool holds_pointer() const;

    //! Tests whether a press on this widget is being held.
    [[nodiscard]] bool pressed() const { return _pressed; }

    //! Tests whether this widget has keyboard focus.
    [[nodiscard]] bool focused() const;

    //! Share of a row's spare width given to this widget. Zero takes none.
    double stretch = 0.0;

    //! Width that overrides \ref natural_width() when non-negative. Negative lets the widget size itself.
    double fixedWidth = -1.0;

    //! Height that overrides \ref natural_height() when non-negative. Negative lets the widget size itself.
    double fixedHeight = -1.0;

    //! Smallest width \ref wanted_width() reports when \ref fixedWidth is not set.
    //!
    //! A row too narrow for the floors of its children overflows and is clipped rather than shrinking them.
    double minWidth = 0.0;

    //! Smallest height \ref wanted_height() reports when \ref fixedHeight is not set.
    double minHeight = 0.0;

    //! Returns \ref fixedWidth when set, otherwise \ref natural_width() raised to \ref minWidth.
    double wanted_width(Typeface &type);

    //! Returns \ref fixedHeight when set, otherwise \ref natural_height() at `width` raised to \ref minHeight.
    double wanted_height(Typeface &type, double width);

    //! Tooltip text shown while the pointer rests on the widget. Empty for none.
    //!
    //! A widget with a hint is hit by \ref at() even when it does not otherwise take the pointer.
    std::string hint;

    //! Pointer cursor shown over the widget.
    Cursor cursor = Cursor::Default;

    //! Returns the cursor to show at `[x, y]`. The default implementation returns \ref cursor.
    //!
    //! Override it for a widget whose parts want different cursors, such as a row with a drag grip.
    [[nodiscard]] virtual Cursor cursor_at(double x, double y) const;

    //! \}

    //! \name Painting
    //! \{

    //! Paints the widget. The default implementation paints each visible child that intersects the area being
    //! repainted, clipped to the region returned by its \ref clips().
    virtual void paint(const Painter &painter);

    //! Returns the area the widget paints into, which is \ref box() unless the widget draws outside it, for
    //! example a shadow or a hover growth. Damage and paint culling both use this area.
    [[nodiscard]] virtual BLRect drawn() const { return _box; }

    //! Returns the area to repaint when the pointer enters or leaves the widget. Defaults to \ref drawn().
    //!
    //! A container whose box is much larger than the part that reacts to the pointer returns only that part.
    [[nodiscard]] virtual BLRect lit_box() const { return drawn(); }

    //! Stores the region children are clipped to in `region` and returns true, or returns false when children
    //! are not clipped. The default implementation returns false. A scroller returns its viewport.
    virtual bool clips(BLRect &region) const;

    //! Marks \ref drawn() for repainting.
    void invalidate() const;

    //! Marks `region` for repainting, clipped by the \ref clips() region of every ancestor. Does nothing while
    //! the widget is not attached to a root.
    void invalidate(const BLRect &region) const;

    //! Marks the part of `region` inside `clip` for repainting, as \ref invalidate(const BLRect &) does.
    void invalidate(const BLRect &region, const BLRect &clip) const;

    //! Moves what is drawn in `region` down by `dy` pixels, up when negative, and repaints only the strip the
    //! move uncovers.
    //!
    //! `region` stays in place, such as the view of a scroller, and is clipped by the \ref clips() region of every
    //! ancestor. Everything the widget and its children draw in it must have moved by `dy`, and the caller repaints
    //! what did not. The whole region is repainted when \ref Root::shift() refuses the move or when `dy` is not a
    //! whole number of window pixels. Does nothing while the widget is hidden or not attached to a root.
    void shift(const BLRect &region, double dy) const;

    //! \}

    //! \name Events
    //! \{

    //! Handles a pointer press inside the widget and returns true when it was taken.
    //!
    //! A widget that takes a press receives \ref drag() and \ref release() for it. The default implementation
    //! returns false.
    virtual bool press(const Pointer &at);

    //! Handles pointer motion while a press taken by \ref press() is held.
    virtual void drag(const Pointer &at);

    //! Handles the end of a press taken by \ref press().
    virtual void release(const Pointer &at);

    //! Called when the pointer moves onto the widget. The default implementation sets \ref hovered() and
    //! repaints \ref lit_box().
    virtual void enter();

    //! Called when the pointer moves off the widget. The default implementation clears \ref hovered() and
    //! \ref pressed() and repaints \ref lit_box().
    virtual void leave();

    //! Handles pointer motion over the widget while no press is held.
    virtual void hover(const Pointer &at);

    //! Called with `inside` true when the pointer moves onto this widget or any descendant, and with false
    //! when it leaves the last of them.
    virtual void within(bool inside);

    //! Handles a wheel scroll of `steps` notches at `at` and returns true when it was consumed. Unconsumed
    //! scrolls are offered to the parent.
    virtual bool wheel(double steps, const Pointer &at);

    //! Handles a sideways wheel scroll of `steps` notches at `at`, positive to the right, as a touchpad or a
    //! tilting wheel sends, and returns true when it was consumed. Unconsumed scrolls are offered to the parent.
    //! The default implementation returns false.
    virtual bool wheel_sideways(double steps, const Pointer &at);

    //! Handles a key press while the widget has focus and returns true when it was consumed.
    virtual bool key(const Key &pressed);

    //! Handles text input, in UTF-8, while the widget has focus.
    virtual void wrote(const std::string &text);

    //! Called at each position while files from another program are dragged over the widget at `at`. Returns
    //! true when the widget would take them there. A widget that returns false leaves the question to its
    //! parent. Nothing says what kind the files are until they are let go. The default implementation returns
    //! false.
    virtual bool drag_files(const Pointer &at);

    //! Called on the widget that last returned true from \ref drag_files() when the files move to another
    //! widget, leave the window or are let go. It comes before \ref drop_files(). The default implementation
    //! does nothing.
    virtual void drag_files_ended();

    //! Handles `paths` let go over the widget at `at` and returns true when the widget took them. Files it
    //! leaves are offered to its parent. A drop may come with no \ref drag_files() before it. The default
    //! implementation returns false.
    virtual bool drop_files(const std::vector<std::string> &paths, const Pointer &at);

    //! Tests whether the widget can receive keyboard focus.
    //!
    //! The default implementation returns true while the widget answers the pointer and is enabled, so every
    //! control is a Tab stop without asking. A widget that takes presses only to sink them, such as a scroller
    //! or a scrim, returns false.
    [[nodiscard]] virtual bool takes_focus() const { return _takesPointer && _enabled; }

    //! Tests whether Return and Space press the widget at its centre when it has focus and lets them pass.
    //!
    //! The default implementation returns true, so any control activates from the keyboard. A widget that
    //! edits or selects text returns false, since a press would move its caret or drop its selection.
    [[nodiscard]] virtual bool activates() const { return true; }

    //! Called when the widget receives keyboard focus. The default implementation repaints it.
    virtual void gained_focus();

    //! Called when the widget loses keyboard focus. The default implementation repaints it.
    virtual void lost_focus();

    //! Returns the place of the widget in Tab order, see \ref set_tab_index(). Zero by default.
    [[nodiscard]] int tab_index() const { return _tabIndex; }

    //! Sets the place of the widget in Tab order.
    //!
    //! Widgets with a positive index come first, in ascending order across the whole page or layer, and the
    //! rest follow in tree order, as do equal indices. Zero, the default, takes the index of the nearest
    //! ancestor that has one, so a form moves as a whole. A negative index takes the widget and everything
    //! under it out of Tab order, though a click still focuses them.
    void set_tab_index(const int value) { _tabIndex = value; }

    //! Returns the deepest visible and enabled widget at `[x, y]` that takes the pointer or has a \ref hint,
    //! or null when there is none. Later children are tested first, as they are painted on top.
    virtual Widget *at(double x, double y);

    //! Tests whether `[x, y]` lies inside \ref box().
    [[nodiscard]] bool holds(double x, double y) const;

    //! \}

    //! \name Animation
    //! \{

    //! Steps animations to the frame time `now` and returns whether any are still running.
    //!
    //! Called every frame while the widget is live, see \ref wake(). Returning false removes it from the frame
    //! loop, and the window sleeps once no widget is live. The default implementation returns false.
    virtual bool advance(double now);

    //! Makes the widget live, so \ref advance() is called from the next frame on.
    void wake() const;

    //! Schedules the widget to become live again at the frame time `when` and returns false.
    //!
    //! Meant to be returned from \ref advance() by a widget that changes at intervals, such as a blinking
    //! caret, so the window sleeps until then instead of running frames at the frame cap.
    [[nodiscard]] bool sleep_until(double when) const;

    //! Returns the current frame time in seconds, or 0 while the widget is not attached to a root. Use it to
    //! start an \ref Anim::Tween from an event handler.
    [[nodiscard]] double now() const;

    //! \}

protected:
    //! Called by \ref place() after the box is set and before \ref arrange().
    virtual void moved() {}

    //! Called when the \ref Theme has changed since the widget was last attached or restyled. Override it to
    //! rebuild anything derived from theme colours.
    virtual void restyle() {}

public:
    // Declared after every older virtual so the vtable slots above keep their place.

    //! Tests whether the widget shows keyboard focus by itself, with a caret or an accent border.
    //!
    //! The default implementation returns false, and the root then draws a ring inside \ref box() while the
    //! widget holds focus it got from the keyboard.
    [[nodiscard]] virtual bool paints_focus() const { return false; }

    //! Brings `wanted`, in window coordinates, into view, for a container that can move its content.
    //!
    //! The default implementation does nothing. The root calls it on every ancestor of a widget that Tab
    //! focused, nearest first.
    virtual void reveal(const BLRect & /*wanted*/) {}

protected:
    //! Repaints what a move from `was`, the area \ref drawn() returned before it, changed on screen. Called by
    //! \ref place() when the box changed during a layout asked for by \ref Root::reflow().
    //!
    //! The default implementation repaints `was` and the area drawn now, except for a plain `Widget`, which
    //! paints only its children and leaves their moves to them. Override it for a widget that knows a smaller
    //! area changed. A subclass that paints should keep the default.
    virtual void repaint_moved(const BLRect &was) const;

    //! Repaints the widget and asks for a \ref Root::reflow(), for a change of the size the widget wants.
    //!
    //! An ancestor may paint from where its children lie while its own box stays, so each one that paints more than
    //! its children is repainted too, through \ref repaint_moved().
    void rearrange() const;

public:
    //! Tests whether the widget repaints every change of its own content as it is made.
    //!
    //! The default implementation returns false. \ref Scroll::refit() then repaints the whole view, and otherwise
    //! moves the pixels of what stayed the same.
    [[nodiscard]] virtual bool repaints_changes() const { return false; }

protected:
    //! Whether \ref at() returns this widget for a point inside it. A control that answers the pointer sets
    //! it in its constructor. A plain container leaves it false so the pointer reaches what is under it.
    bool _takesPointer = false;

    //! Attaches this widget and all of its descendants to `root`.
    void attach(Root *root);

    //! Box in window coordinates, set by \ref place().
    BLRect _box{};

private:
    // Narrows `region` to what the ancestors clip to, and answers false when nothing of it is left.
    bool in_view(BLRect &region) const;

    std::vector<Ptr> _children;
    Widget *_parent = nullptr;
    Root *_root = nullptr;
    std::uint32_t _revision;

    int _tabIndex = 0;

    bool _visible = true;
    bool _enabled = true;

    bool _hovered = false;
    bool _pressed = false;

    friend class Root;
};
}


#endif //TTK_TOOLKIT_WIDGET_H
