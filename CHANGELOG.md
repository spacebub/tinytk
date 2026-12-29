# Changelog

## 1.27.0 - 2026-12-30

### Added

- `Scroll::carry` moves what is drawn in the view without scrolling, for content that lost its first rows
- `Pixels::floor` moves a position down to a whole pixel of the window
- `Widget::repaints_changes` lets the content of a `Scroll` say that it repaints its own changes, so a refit does not repaint the whole view

### Changed

- Scrolling a `TextEdit`, dragging its bar, selecting in it and adding or removing lines repaint only what changed instead of the whole view
- A `TextView` that streams output or has a selection dragged over it repaints only the rows that changed
- Rows of a `TextView` are a whole number of window pixels tall, so its text can sit slightly closer together or further apart than before
- A `Label`, `Pill`, `Button` or `Select` that changes size repaints what moved and the widgets around it that paint something, instead of always the whole window. Override `Widget::repaint_moved` in a window frame that only fills its background to gain from it
- A control that changes size in a dialog repaints the card instead of the whole window
- Moving the pointer over a menu, an open select or the file picker repaints only the rows it leaves and enters
- `Root::shift` refuses a region that a later sibling is drawn over, and any region while a reflow is due

### Fixed

- Rows no longer keep an old picture when a view scrolls in the same frame as a collapsible panel in it moves them
- Text appended to a `TextView` after its unfinished last row was dropped, or after `set_run`, starts a new row

## 1.26.0 - 2026-12-28

### Added

- `Widget::shift` moves what is drawn in a region up or down and repaints only the strip the move uncovers, for a widget that slides or scrolls its own content

### Changed

- A scroller inside another scroller or a panel that clips moves its pixels instead of repainting its whole view
- `Root::shift` accepts a region inside the clip of every ancestor, and refuses one under the focus ring of the widget it moves
- Closed collapsible panels no longer measure or place their body, and the layout of a `Root::reflow` leaves out hidden widgets

## 1.25.0 - 2026-12-28

### Added

- `FilePicker::open` takes a function that can refuse a listed file with a short reason. The file stays in the
  listing, grayed out beside the reason, and cannot be marked

### Changed

- Bumped SDL 3.4.20 to 3.4.22, and asmjit to its latest commit

## 1.24.0 - 2026-12-07

### Added

- `Pixels::nearest` moves a position to the nearest whole pixel of the window, for a widget that places a
  sheet or a glyph itself

### Fixed

- At a fractional display scale, text, lines and glyphs in a scrolled view no longer land one pixel off
  in the rows a scroll uncovers
- `Painter::baseline` gives the baseline `label()` and `row()` draw on at a fractional display scale
- At a fractional display scale, a scrolled view off the pixel grid no longer leaves a stale row of pixels
  next to the strip a scroll uncovers

## 1.23.0 - 2026-12-07

### Added

- `Root::reflow` lays out the tree and repaints only what moved, for a change that only moves or resizes
  widgets, such as a slide that asks for a layout every frame. A widget repaints its move through the
  protected `Widget::repaint_moved`, which one that knows a smaller area changed can override

### Changed

- `CollapsiblePanel` and `DisclosureHeading` slide with `Root::reflow`, so a slide repaints the panel and
  what moves below it rather than the whole window

### Fixed

- At a fractional display scale, a clipped widget repainted in part no longer loses a row of pixels at the
  edge of its clip

## 1.22.0 - 2026-12-06

### Added

- `Shell` follows the display scale on Wayland, X11 and Windows, so a window is sharp and the same size
  at any scale. The `TTK_SCALE` environment variable overrides it (#1)
- `compose` takes a scale and paints the tree that many pixels to a unit (#1)
- `Pixels::scale` returns the display scale. `Pixels::Window` lets a widget draw straight in pixels of the
  window, for an image it keeps at the display scale (#1)
- Text, icons, fills, rounded boxes and outlines land on whole pixels at any scale, so they stay crisp at
  125% and 150% too (#1)

### Changed

- `Shell` sizes, the minimum size and the size from `Shell::geometry` are in logical pixels. One logical
  pixel is one pixel at 100% and two at 200%. `Shell::resized` reports logical pixels too, and a window
  larger than the display is cut to fit it (#1)
- `Root::Shift::dy` and the distance given to `Root::shift` are fractional, as the offset of a `Scroll`
  is whole pixels of the window rather than logical ones (#1)

## 1.21.1 - 2026-12-06

### Changed

- `CollapsiblePanel::follow_open` also works on a panel that is already open. On the next `set_open(true)`
  the body slides to its new height and the panel scrolls into view. A control in the heading can switch
  what the body shows and bring it into view
- `CollapsiblePanel` and `DisclosureHeading` scroll in the same frame as they slide, so the page no longer
  shows a frame of the slide before the scroll catches up

## 1.21.0 - 2026-12-06

### Added

- `CollapsiblePanel::follow_open` makes the next opening scroll into view, for a control in the heading that
  opens the panel

### Changed

- `CollapsiblePanel` and `DisclosureHeading` scroll into view while a click opens them. A section taller than
  the view stops with its heading at the top

## 1.20.0 - 2026-12-05

### Added

- `Select::compact` makes a select 32 pixels high and as wide as the value it shows, up to a given width.
  Its open list is as wide as its widest option
- `Select::set_required` marks a select as one that must have a value. While it shows nothing, its outline
  and placeholder turn the warning colour

## 1.19.0 - 2026-11-29

### Added

- `Select::editable` makes the field of a select a text input, so a value can be typed beside the listed
  options. A click on the chevron still opens the list. `Select::set_text` shows a typed value
- `Select::manual` hides the input of an editable select behind a row at the foot of the list. A kept typed
  value shows a tag and a warning outline
- `Stepper::editable` lets the number of a stepper be typed
- `TextBox::select_on_focus` selects the whole text when the field gains focus, and `TextBox::unfocused` is
  called when it loses focus

### Fixed

- The buttons of a stepper follow a new value or range at once, not at the next layout

## 1.18.0 - 2026-11-28

### Added

- `Selection` keeps the selected rows of a list the way a file manager does, with click, Ctrl, Shift and
  Ctrl+Shift
- `Field::compact` makes a field 26 pixels high
- Ctrl+A in the file picker marks every file when several can be picked
- `FilePicker::click` applies a click with Ctrl and Shift, and `FilePicker::mark_all` marks every entry

### Changed

- In a file picker that takes several files, Shift+click marks a run of files. The next Shift+click moves the
  run, and Ctrl+Shift+click keeps it
- Ctrl+click and Shift+click mark folders when the picker takes several folders
- The picked files come back in list order, after those picked in other folders

## 1.17.2 - 2026-11-27

### Fixed

- A switch that moves while its marker slides no longer leaves the marker behind
- A switch that narrows while its marker slides no longer leaves part of the marker outside it
- An open dropdown list or menu closes when its control scrolls or moves, instead of staying behind
- Dragging a scroll bar no longer jumps when the page moves the scroller during the drag
- A card held in a reorderable grid stays under the pointer while the grid scrolls, and drops where it is shown

## 1.17.1 - 2026-11-26

### Added

- `folded_width` measures the widest line of a run the way `fold_spans` folds it

### Fixed

- Short tooltips no longer break onto a second line
- A tooltip with a line break is as wide as its longest line, not all of its lines together
- The text of a toast no longer runs past the bottom of the toast

## 1.17.0 - 2026-11-26

### Added

- `Glyph::Chevron`, a chevron pointing down

### Changed

- `Select` and the collapsible panels mark that they open with a chevron in place of an arrow

## 1.16.0 - 2026-11-26

### Added

- `ReorderGrid::set_sections` splits the cells into sections, each under a header strip the owner
  paints. A drag carries a cell into another section, and a closed section takes it without opening
  a cell
- `Select::set_headings` puts rows in the open list that name the options below them
- `MultistateSwitch::compact` draws the switch at the small control height
- `TTK_OFFSCREEN` builds the SDL offscreen video driver, for headless runs

## 1.15.1 - 2026-11-23

### Added

- `TextEdit::pass_keys` names the keys a focused editor leaves to its ancestors and the window
  shortcuts

## 1.15.0 - 2026-11-22

### Added

- `TextView::set_rich` shows a `RichText`, a document of styled text built block by block
- `ttk::markdown` reads Markdown into one through md4c

## 1.14.3 - 2026-11-16

### Changed

- Text is drawn from cached masks cut to the rows its ink covers. A face reserves room below the
  baseline for its deepest glyph rather than its tallest, so `Typeface::bleed` is smaller too
- `Painter::round` fills the straight middle of a rounded rectangle as a plain rectangle and
  rasterises only the corners, as `Painter::outline` already did
- The text run caches keep each hash beside its entry, so a lookup no longer hashes again the runs
  it passes over
- Rounding on the paint path no longer calls into the C library
- A `TextEdit` repaints only the rows an edit or a caret move changes. Its undo history drops the
  oldest change without moving the rest
- The benchmark suite has a session that drives a whole window: the pointer, the wheel, keys,
  popups, dialogs, notices, tips, a card drag and a resize. Each one reports the pixels a frame
  repainted

### Fixed

- A scroll under an empty dialog, notice or tip layer moves the pixels on screen. The empty layers
  covered the window, so every scroll repainted all of it
- A widget erased from the tree has its area repainted. A closed menu stayed on screen until
  something else painted over it

## 1.14.2 - 2026-11-14

### Fixed

- A `Check` ticked before it is in a root, such as while a dialog is built, is drawn ticked. It used
  to start its animation with nothing to advance it, so the box looked empty

## 1.14.1 - 2026-11-14

### Added

- `Check` takes an optional text, drawn to the right of the box. A click on the text toggles it as a
  click on the box does, and a click past the end of the text misses. `set_text()` and `text()`
  change and read it

## 1.14.0 - 2026-11-14

### Added

- `Glyphs::add()` takes a `Glyphs::Custom` shape, an SVG path to stroke, one to fill, or both, and
  returns a `Glyph` for it. Menus, buttons, fields and anything else that takes a glyph draw it as
  they draw the built-in ones, from the same cached masks. A shape whose paths do not parse is
  refused, and `Glyphs::sheet()` still holds only the built-in set

## 1.13.0 - 2026-11-14

### Added

- `Placement::fit()` moves a window position onto the connected displays. A window keeps its
  position when the strip along its top can be reached on one of them. Any other window moves the
  shortest way onto the nearest display

### Changed

- `Shell::set_geometry()` takes the position as an optional point. A position can be negative, as
  on a display left of or above the primary one, and an empty one leaves the placement to the
  desktop. The position is fitted onto the connected displays with `Placement::fit()`, so a window
  saved on a display that is gone opens where it can be reached. A new `maximized` argument shows
  the window maximized, and a restore then returns to the size and position given
- `Shell::geometry()` reports the position and size a restore returns to while the window is
  maximized, minimized or fullscreen

## 1.12.0 - 2026-11-14

### Added

- Files dragged in from another program reach the widgets. `Widget::drag_files()` is asked at each
  position whether the widget would take them there, `Widget::drag_files_ended()` tells the taker the
  drag moved on or ended, and `Widget::drop_files()` hands over the paths let go. Each goes to the
  widget under the pointer first and then up through its parents
- `Root::drag_files()`, `Root::drag_files_ended()` and `Root::drop_files()` route them, and
  `Root::drag_target()` names the widget that would take the files. `Shell` feeds them from the SDL
  drop events. A drop closes an open popup first, as a press does
- `FilePicker::passes()` tests a file name against picker filters, so files that arrive another way,
  such as a drop, can be held to the same kinds

## 1.11.0 - 2026-11-14

### Added

- `Widget::activates()` says whether Return and Space press the focused widget at its centre. It is
  true by default and false for `TextBox`, `TextEdit` and `TextView`, so the root never clicks a widget
  that edits or selects text

### Changed

- A focused `TextEdit` consumes every key, so nothing around it acts on a key typed into it, and only
  the pointer moves focus out. Tab with Shift or Ctrl inserts spaces as Tab does instead of moving
  focus, and Alt+Tab types nothing. Return and Tab in a read-only editor do nothing instead of passing
  on. Escape closes an open popup, such as the settings menu, and otherwise does nothing
- `TextBox` consumes Space with any modifier, and `TextView` consumes Return and Space, so none of them
  reach an application shortcut
- Home and End in a `TextEdit` go to the start and the end of the line, even when it wraps over
  several rows. Home no longer stops at the first non-blank character first

### Fixed

- A space typed into a `TextBox` or `TextEdit` could land in the middle of the editor. The root took
  the Space key, with or without Ctrl or Alt, as a click on the focused editor, which moved the caret
  before the space arrived. Quick spaces in a `TextEdit` could also select and replace a word or a line
- Return or Space in a `TextView` or a read-only `TextEdit` dropped the selection the same way

## 1.10.0 - 2026-11-14

### Added

- `Select::set_disabled` marks options that cannot be picked. They draw faint, take no click or
  hover tint, and the arrow keys step over them

### Changed

- `Button::set_text` asks for a layout when a visible button without a fixed width wants a
  different width, so a button sized by its row shows a longer label whole at once. A button
  placed by hand should set `fixedWidth`

### Fixed

- Up and Down on a `Select` whose current index is out of range step from the nearer end instead of
  reporting an index past the options

## 1.9.0 - 2026-11-14

### Changed

- `Field` no longer reserves room for a hidden badge. Its caption row is as tall as the label, as on
  `Select`, `Stepper` and `Fact`, and grows only while a badge shows. A row that mixes them now lines
  up both its captions and its boxes, and every `Field` with a caption is 5 pixels shorter
- `Pill::set_text` asks for a layout when a visible pill without a fixed width wants a different width,
  so a pill sized by its row shows a longer text whole. A pill placed by hand or stretched by its row
  should set `fixedWidth`
- A section caption ends on a whole pixel, so the frame of the control under it is drawn sharp

## 1.8.3 - 2026-11-13

### Fixed

- `Text::parse_arguments` follows the Windows argv rules on Windows, so a path such as
  `C:\dir\file` keeps its backslashes. A new `Text::Quoting` argument picks shell or Windows rules
  and defaults to those of the system the program runs on
- `Text::quote_argument` left a carriage return unquoted, so the argument split in two when read
  back

## 1.8.2 - 2026-11-13

### Added

- `Typeface::load(directories)` looks for the fonts under the given directories instead of the
  system font directories
- `cmake -P cmake/Update.cmake` lists newer releases of the pinned dependencies and applies them
  once confirmed

### Changed

- SDL 3.4.18 to 3.4.20, Google Benchmark 1.9.5 to 1.10.0 and GoogleTest 1.17.0 to 1.18.0

### Fixed

- `Typeface::load` found no font on Fedora and openSUSE, and on Arch without Noto or DejaVu, since
  it knew each font by a fixed path. It now knows them by file name. It tries the subdirectories
  that common distributions use, then searches `$XDG_DATA_HOME/fonts`, `~/.fonts`,
  `/usr/local/share/fonts` and `/usr/share/fonts` at any depth
- Adwaita Sans, Adwaita Mono and the variable Noto Sans files load on a machine that carries no
  other known font. A variable font is drawn at its regular weight

## 1.8.1 - 2026-10-23

### Added

- Benchmarks of a card-sized outline on whole and half pixels, and of a pill's

### Changed

- Improve `Painter::outline` performance

## 1.8.0 - 2026-10-21

### Added

- `Typeface::caps` gives how far the capitals of a font reach above the baseline, taken from the
  H for a face that gives no cap height, such as the monospace faces
- `Typeface::baseline` and `Painter::baseline` give the baseline, on a whole pixel, that centres
  the capitals on a middle or in a box
- `Painter::row_on` draws a row on a given baseline, with or without bands, so the parts of a
  line set in different faces sit on one baseline

### Changed

- `Painter::row`, `Painter::label`, `Typeface::draw_centred` and letter-spaced labels centre the
  capitals in the box instead of the line box. Sans text sat about 0.4 pixels low and monospace
  about 0.25 pixels high, so the two side by side were often a pixel apart and digits sat high in
  a round badge. Text centred in a box can move by a pixel
- A toast's dot sits level with the middle of its first line's capitals, and a TextEdit's
  placeholder on the baseline of the first line's text

## 1.7.3 - 2026-10-21

### Added

- A benchmark of a wrapped label's natural width at one, two and eight sentences

### Fixed

- A wrapped label measured every word of its text again each time it was asked for its natural
  width. It now keeps the width until its text or face changes

## 1.7.2 - 2026-10-20

### Fixed

- `Shell` lets the screensaver run and the machine sleep, which SDL blocks for as long as video is
  up unless told otherwise

## 1.7.1 - 2026-10-17

### Added

- `Widget::wheel_sideways` takes the sideways part of a wheel event, positive to the right, as a
  touchpad or a tilting wheel sends it. `Root::wheel(steps, across, at)` offers each part that is
  not zero to the widget under the pointer and then its ancestors, so a touchpad scrolls both ways
  at once
- `TextEdit` scrolls sideways by 3 columns per notch of a sideways wheel, and leaves it to its
  parent when there is nothing to the side

### Fixed

- `Shell` passes the wheel's sideways part on instead of dropping it, and fills in the Ctrl and
  Shift held, so Shift and the wheel scroll a `TextEdit` sideways in a window as well as in tests

## 1.7.0 - 2026-10-17

### Changed

- A dialog shown over another no longer hides it from view. The covered dialog is drawn under the
  one on top, and still takes no pointer, keys or focus
- A dialog closed with `Dialog::set_open(false)` before another covered it stays closed when the
  one on top is taken down

### Added

- Benchmarks of the dialog layer: a full paint, a relayout and a small frame with one to three
  dialogs stacked, and showing one dialog over another

## 1.6.0 - 2026-10-16

### Added

- `TextEdit::Decorator`, attached with `TextEdit::decorate`, colours runs of a line, washes a
  line, marks it in the gutter or draws it instead of its text. It is asked only about lines
  being repainted, and an editor without one does no extra work
- `TextEdit::selected`, `caret`, `on_select`, `select`, `go_to` and `insert`, and the line
  lookups `line_count`, `line_of`, `line_start` and `line_end` made public
- `Spinner`, a turning arc for work under way, with `Spinner::render` to paint one inside
  another widget
- `Painter::row` and `Typeface::draw_once` take bands that colour stretches of a line from one
  composed mask
- Benchmarks of a decorated TextEdit page and of typing into 50 000 lines
- `MultistateSwitch::fill` spreads the choices across the whole width of the box
- `TextEdit::spot` and `text_box` give where a character and the text are on screen, and
  `TextEdit::on_scroll` tells when the view scrolls, for something laid over the text to follow it
- `Root::set_modified_activation`, off, leaves Return and Space held with Ctrl or Alt to the
  window's shortcuts instead of clicking the focused control, which they still do by default
- `TextEdit::bare` draws the editor on the window's background, without its own body, border
  and gutter shading

### Fixed

- A label elided to its rows measured its text as one run but folded it word by word, so at
  exactly its natural width it could break its own text and elide it
- A widget that repainted while the root was being destroyed wrote into the root's freed damage
  lists. The root now detaches its tree first, so such a widget finds no root

## 1.5.4 - 2026-10-15

### Fixed

- `Root` attaches its page and layers on construction, so a widget added before the first
  `settle()` has a root from the start. A `wake()` or `now()` from a sync that runs before the
  first frame is no longer lost, and a tween started there runs

## 1.5.3 - 2026-10-14

### Added

- `Label::elide(rows)` caps a wrapped label at a row count, cutting the last line shown with an
  ellipsis. A positive count turns `wrap()` on and zero lifts the cap

## 1.5.2 - 2026-10-13

### Added

- `WlShm::open` takes a `wl_display` and `wl_surface` obtained elsewhere
- Tests of the `wl_shm` ring against a compositor of the suite's own, made of libwayland-server

### Fixed

- A `wl_shm` buffer taken back while the compositor holds it goes under a new `wl_buffer`, so the
  compositor's late release of the old one no longer frees it while it is attached again
- The `wl_shm` stride is computed in 64 bits, so a width past 2^29 pixels is refused instead of
  overflowing
- `WlShm::acquire` keeps `Target::fresh` until the held buffer is presented
- `Damage::shift` adds nothing for a move of at least the region height, and overflows on none

## 1.5.1 - 2026-10-13

### Changed

- The fetched SDL is patched so its Wayland driver no longer damages the whole surface after
  every frame callback. The compositor now receives only the rectangles the toolkit painted,
  which cuts its upload and GPU work while the toolkit's own paint work stays the same

## 1.5.0 - 2026-10-13

### Added

- A GoogleTest suite under `tests/`, one program per area, every test registered with ctest
  so `ctest -j` runs them in parallel. Fetched only with `TTK_TESTS=ON`
- Benchmarks for damage tracking, clip culling and the caret blink
- `Typeface::bleed` and a `Widget::invalidate(region, clip)` overload

### Changed

- Presentation happens on the CPU alone and SDL is built without its render API
- Damage is tracked as bounded pixel sets and only the strips that changed are repainted.
  A frame with many scattered regions folds them into one rectangle
- Culled fills, hit tests and the caret blink cost nothing on the paint path, and Release
  builds align functions to cache lines
- `Json::Doc` takes its text as a `std::unique_ptr<char[]>`
- The clang-format configuration is shared with qzdl and applied, with the hand laid tables
  guarded

### Fixed

- `Json::read_file` no longer reads past its buffer and refuses a directory
- `fit_path` elision, `natural_less` on unsigned numbers and `bytes` rolling over to the next unit
- `Typeface::at` before a font is loaded
- Glyph masks keep their full ink instead of clipping the outer pixels
- Scroll's columns off the grid edge
- `Code::Delete` matches SDL's key code
- A Painter with an empty clip, and Root regions damaged before its first size
- Toasts stop ticking once nothing is showing
- FilePickerDialog answers `said()` in every mode and the picker dismisses after a push
- Button and Pill labels elide instead of overflowing
- StatusIndicator restarts its blink and times it against the last beat
- TextEdit word movement to the right and rewrapping after `wrapped(false)`
- The caret blink checks in TextBox and TextEdit
- A use after free in `Dialog::release`

## 1.4.1 - 2026-10-13

### Changed

- The caret stops blinking in an inactive window and the loop idles while the window is unseen
- Neighbouring marked rows in the file picker keep a gap between them

## 1.4.0 - 2026-10-12

### Changed

- The loop blocks until something happens. `Shell::nudge` wakes it for touches made during
  a frame
- Nothing is allocated per frame in the paint path or per sync in the setters

### Fixed

- 23 clang-tidy findings

## 1.3.2 - 2026-10-11

### Fixed

- The file picker list repaints when a single pick moves to another file

## 1.3.1 - 2026-10-10

### Changed

- SDL is built without the drivers, X11 extensions and services the toolkit never uses

## 1.3.0 - 2026-10-10

### Added

- Automatic tab order across the window. Tab and Shift+Tab move focus, and a popup closes when
  focus leaves it

## 1.2.3 - 2026-10-10

### Changed

- SDL 3.2.24 to 3.4.18

## 1.2.2 - 2026-10-10

### Added

- A globe glyph

## 1.2.1 - 2026-10-03

### Added

- `Button::Kind::Success` with the `successHover` and `successText` palette slots

## 1.2.0 - 2026-10-03

### Added

- Programs can define their own Button kinds, StatusIndicator tones and palette-derived Tones
- A clang-format configuration with a 120 column limit

## 1.1.4 - 2026-10-02

### Changed

- The public headers are documented

### Fixed

- `TextView::drop_rows` on a wrapped run, Card painting over its content and Maximize leaking
  its stroke width

### Removed

- Unused code in FilePicker

## 1.1.3 - 2026-10-01

### Changed

- An optimisation level or an LTO flag given through `CMAKE_CXX_FLAGS` takes precedence over the
  toolkit's own

## 1.1.2 - 2026-09-26

### Changed

- `wl_shm` presentation is offered on Linux only

## 1.1.1 - 2026-09-26

### Changed

- Release builds at O2. The shadow blur is vectorised with AVX2 tiers, outlines are filled as
  rings, the run caches drop their string keys, and the text editor's line indexing and
  wrapping is vectorised

## 1.1.0 - 2026-09-26

### Added

- Presentation through `wl_shm` buffers of the toolkit's own on Wayland, on by default

### Fixed

- A link time error in `ttk::Json`
- Garbled output from processes run in pty mode, which now get a minimum column count

## 1.0.0 - 2026-09-25

### Fixed

- The Windows build

## 0.1.8 - 2026-09-25

### Added

- TextEdit, a multi-line editor
- A TextView benchmark

### Changed

- TextView is far faster

## 0.1.7 - 2026-09-24

### Removed

- The git revision CMake helper

## 0.1.6 - 2026-09-24

### Changed

- The sanitizer option is renamed `TTK_SANITIZE` so it does not clash with consumers

## 0.1.5 - 2026-09-24

### Changed

- Notifications talk to D-Bus directly, so libdbus is no longer a hard dependency
- The build is split into parts that can be switched off one by one

## 0.1.4 - 2026-09-24

### Added

- Desktop notifications

## 0.1.3 - 2026-09-24

### Fixed

- The Windows build

## 0.1.2 - 2026-09-24

### Fixed

- Performance regressions in the theme

## 0.1.1 - 2026-09-24

### Changed

- The theme is reworked into palette slots with a revision that restyles widgets

## 0.1.0 - 2026-09-19

### Added

- First release
