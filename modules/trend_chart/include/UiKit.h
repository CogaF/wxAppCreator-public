/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

#pragma once

#include <wx/colour.h>
#include <wx/graphics.h>
#include <wx/iconbndl.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/window.h>

#include <functional>
#include <string>
#include <vector>

/*!
 * \file UiKit.h
 * \brief Themes and theme-drawn controls in two files that need nothing but wxWidgets 3.2+ - copy
 * UiKit.h / UiKit.cpp into any project.
 *
 * Sixteen themes, eight light and eight dark:
 *  - **Light** / **Dark**: the system's own look (Dark with plain dark colours).
 *  - **Cloud** (light grey) / **Midnight** (dark blue): a slate palette with a blue accent.
 *  - colour tones, each light and dark: green **Mint** / **Forest**, orange **Apricot** / **Ember**,
 *    pink **Blossom** / **Mulberry**, bordeaux **Rosewood** / **Merlot**, teal **Lagoon** / **Abyss**,
 *    lavender **Lavender** / **Plum** - soft tinted surfaces and an accent of the colour.
 *  All but Light / Dark colour every window, dialog and message box; the status colours (ok / warn / bad)
 *  stay the same in every light theme and in every dark one, so they keep their meaning.
 *
 * Integration in an existing application:
 *  1. Add UiKit.h / UiKit.cpp to the project.
 *  2. In `OnInit()`, before the first window: `UiKit::init(UiKit::fromName(savedThemeName));` - every
 *     frame and dialog shown from then on is themed (and gets the icon given with setAppIcon()).
 *  3. Optional: `wxMessageBox(` -> `UiKit::messageBox(` (same arguments) for themed message boxes;
 *     `UiKit::switchTo(kind)` for a live switch; the controls below for the painted look.
 *
 * The controls (Button, Chip, Pill, Segmented, Text, Card) read the palette every time they paint, so
 * the ones already made and every future one follow a theme change by themselves. They are drawn on
 * their parent's background colour unless given a surface. In Light / Dark they use Cloud's / Midnight's
 * colours for themselves.
 */
namespace UiKit {

	//! The themes (the numbers are stable: add new ones at the end).
	enum class Kind {
		Light = 0, Dark, Cloud, Midnight,
		Mint, Forest,       //!< green: light / dark
		Apricot, Ember,     //!< orange
		Blossom, Mulberry,  //!< pink
		Rosewood, Merlot,   //!< bordeaux
		Lagoon, Abyss,      //!< teal
		Lavender, Plum,     //!< lavender
		Count
	};

	/*! \brief The colours of a theme (Light shares Cloud's, Dark shares Midnight's - for the controls). */
	struct Palette {
		wxColour bg;       /*!< behind everything */
		wxColour paper;    /*!< inputs in Midnight */
		wxColour ink;      /*!< text */
		wxColour muted;    /*!< secondary text, captions */
		wxColour line;     /*!< separators */
		wxColour ok;       /*!< status: good */
		wxColour warn;     /*!< status: attention */
		wxColour bad;      /*!< status: error / alarm */
		wxColour info;     /*!< accent, links, selection */
		wxColour off;      /*!< status: inactive */
		wxColour surf;     /*!< panels of frames and dialogs in Cloud; buttons */
		wxColour surf2;    /*!< panels in Midnight, inputs in Cloud, cards */
		wxColour surfLine; /*!< borders */
	};

	// --- Setup ------------------------------------------------------------------------------------

	/*! \brief Call once in OnInit() before the first window: the system appearance (wxWidgets 3.3+) and the
	 *  window filter that themes every frame / dialog as it is shown. */
	void init(Kind kind);
	/*! \brief Live switch: every open window now, every window shown later. Returns true if the parts
	 *  drawn by the system switched too (wxWidgets 3.3.4+), false if they follow at the next start. */
	bool switchTo(Kind kind);
	/*! \brief The theme in use. */
	Kind kind();
	/*! \brief The theme given to init(). */
	Kind startupKind();
	/*! \brief Dark, Midnight and the dark tones (Forest, Ember, Mulberry, Merlot, Abyss, Plum) are dark. */
	bool isDark(Kind k);
	bool isDark();
	/*! \brief Every theme but Light / Dark colours the windows with its palette. */
	bool colouredWindows(Kind k);
	/*! \brief The eight light themes / the eight dark ones, in menu order. */
	std::vector<Kind> lightKinds();
	std::vector<Kind> darkKinds();
	/*! \brief "Mint (light green)" - English, for a menu (translate it with your own tr()). */
	const char* displayName(Kind k);
	/*! \brief "Mint" - English, short (a toggle). */
	const char* shortName(Kind k);
	/*! \brief The palette of `k` / of the theme in use. */
	const Palette& palette(Kind k);
	const Palette& pal();
	/*! \brief Background of frames and dialogs (Cloud: grey, Midnight: blue-grey). */
	wxColour dialogSurface();
	/*! \brief "light", "dark", "cloud", "midnight", "mint", "forest"... (for the settings file) and back (unknown = Light). */
	const char* name(Kind k);
	Kind fromName(const std::string& name);
	/*! \brief Every window shown without an icon gets these (e.g. wxIconBundle("appicon", nullptr) on MSW). */
	void setAppIcon(const wxIconBundle& icons);
	/*! \brief Themes `win` and its children now (done automatically for every window shown). */
	void applyColours(wxWindow* win);
	/*! \brief Themes `win` for `k` (Light / Dark: the plain system colours of earlier versions). */
	void applyColours(wxWindow* win, Kind k);

	/*!
	 * \brief Preview: the top-level window `tlw` (e.g. a theme window) is coloured and painted in theme `k` while the program
	 * keeps its own theme. The painted controls and cards in it read pal() as `k`. endPreview() before it is destroyed.
	 */
	void setPreview(wxWindow* tlw, Kind k);
	void endPreview(wxWindow* tlw);
	/*! \brief While it lives, pal() is the palette of win's window (its preview theme, if it has one) - for painting code. */
	class PaletteScope {
	public:
		explicit PaletteScope(wxWindow* win);
		~PaletteScope();
		PaletteScope(const PaletteScope&) = delete;
		PaletteScope& operator=(const PaletteScope&) = delete;
	private:
		const Palette* _before;
	};

	/*!
	 * \brief wxMessageBox() in the theme's colours (the native Windows box ignores them): the same
	 * arguments (wxOK / wxYES_NO / wxCANCEL / wxHELP, wxICON_*, wxNO_DEFAULT / wxCANCEL_DEFAULT) and the
	 * same results (wxOK, wxYES, wxNO, wxCANCEL, wxHELP). Ctrl+C copies the text; a long text scrolls.
	 * In Light / Dark, or outside the GUI thread, it is wxMessageBox().
	 */
	int messageBox(const wxString& message, const wxString& caption = wxMessageBoxCaptionStr, long style = wxOK | wxCENTRE,
		wxWindow* parent = nullptr, int x = wxDefaultCoord, int y = wxDefaultCoord);

	// --- Drawing helpers ----------------------------------------------------------------------------

	/*! \brief Blend of two colours (t = 0 -> a, 1 -> b). */
	wxColour mix(const wxColour& a, const wxColour& b, double t);
	/*! \brief `base` with the point size changed by `delta`, optionally bold / monospace. */
	wxFont font(const wxFont& base, int delta, bool bold, bool mono = false);
	/*! \brief A rounded rectangle; a transparent colour (alpha 0) skips the fill / the border. */
	void roundRect(wxGraphicsContext* gc, const wxRect2DDouble& r, double radius, const wxColour& fill, const wxColour& border,
		double borderWidth = 1.0);
	/*! \brief `text` shortened with an ellipsis to fit `maxWidth` with the font set on `gc`. */
	wxString fitText(wxGraphicsContext* gc, const wxString& text, double maxWidth);
	/*! \brief `text` in capitals, accented letters too ("Velocità" -> "VELOCITÀ"), whatever the C locale. */
	wxString upper(const wxString& text);

	// --- Controls -----------------------------------------------------------------------------------

	/*! \brief Base of the painted controls: drawn on `surface()` (default: the parent's background). */
	class Painted : public wxWindow {
	public:
		Painted(wxWindow* parent, std::function<wxColour()> surface = nullptr);
		void setSurface(std::function<wxColour()> surface) { _surface = std::move(surface); Refresh(); }
		/*! \brief The colour it is drawn on. */
		wxColour surface() const;
	protected:
		std::function<wxColour()> _surface;
		virtual void paint(wxGraphicsContext* gc, const wxSize& size) = 0;
	private:
		void _onPaint(wxPaintEvent&);
	};

	/*! \brief A button: wxEVT_BUTTON on click, Enter / Space when focused. */
	class Button : public Painted {
	public:
		enum class Style { Normal, Ghost, Accent, Danger, Success };
		Button(wxWindow* parent, const wxString& label, Style style = Style::Normal, int pointDelta = 0, std::function<wxColour()> surface = nullptr);
		void SetLabel(const wxString& label) override;
		wxString GetLabel() const override { return _label; }
		bool Enable(bool enable = true) override;
		void setStyle(Style s) { _style = s; Refresh(); }
		/*! \brief At least as wide as this text (for labels that change). */
		void setMinLabel(const wxString& text) { _minLabel = text; InvalidateBestSize(); }
	protected:
		wxSize DoGetBestClientSize() const override;
		void paint(wxGraphicsContext* gc, const wxSize& size) override;
	private:
		wxString _label, _minLabel;
		Style    _style;
		bool     _hover = false, _pressed = false;
		void _fire();
	};

	/*! \brief An outlined rounded chip with a state colour and icon (status strips); optionally clickable (wxEVT_BUTTON). */
	class Chip : public Painted {
	public:
		enum class State { Ok, Warn, Bad, Off, Rec };
		Chip(wxWindow* parent, const wxString& text = wxString(), State state = State::Off, bool clickable = false, std::function<wxColour()> surface = nullptr);
		void set(const wxString& text, State state);
	protected:
		wxSize DoGetBestClientSize() const override;
		void paint(wxGraphicsContext* gc, const wxSize& size) override;
	private:
		wxString _text;
		State    _state;
	};

	/*! \brief A small filled tag ("ON", "NO REPLY"); clickable when given a handler. */
	class Pill : public Painted {
	public:
		enum class Tone { On, Off, Warn, Bad };
		Pill(wxWindow* parent, const wxString& text = wxString(), Tone tone = Tone::Off, std::function<wxColour()> surface = nullptr);
		void set(const wxString& text, Tone tone);
		void onClick(std::function<void()> fn) { _click = std::move(fn); SetCursor(_click ? wxCursor(wxCURSOR_HAND) : wxNullCursor); }
	protected:
		wxSize DoGetBestClientSize() const override;
		void paint(wxGraphicsContext* gc, const wxSize& size) override;
	private:
		wxString _text;
		Tone     _tone;
		std::function<void()> _click;
	};

	/*! \brief "A | B | C" toggle; wxEVT_BUTTON with GetInt() = the selected index. */
	class Segmented : public Painted {
	public:
		Segmented(wxWindow* parent, const std::vector<wxString>& items, std::function<wxColour()> surface = nullptr);
		void setSelection(int index) { _sel = index; Refresh(); }
		int selection() const { return _sel; }
		void setItems(const std::vector<wxString>& items) { _items = items; InvalidateBestSize(); Refresh(); }
	protected:
		wxSize DoGetBestClientSize() const override;
		void paint(wxGraphicsContext* gc, const wxSize& size) override;
	private:
		std::vector<wxString> _items;
		int _sel = 0;
	};

	/*! \brief Painted text: Label (small caps, muted), Normal, Bold, Big (a value), Mono. */
	class Text : public Painted {
	public:
		enum class Kind { Label, Normal, Bold, Big, Mono };
		Text(wxWindow* parent, const wxString& text, Kind kind = Kind::Normal, std::function<wxColour()> surface = nullptr);
		void set(const wxString& text);
		/*! \brief A colour of its own, e.g. []() { return UiKit::pal().ok; } (it follows the theme). */
		void setColour(std::function<wxColour()> colour) { _colour = std::move(colour); Refresh(); }
		/*! \brief Long text ends with an ellipsis where the space ends (and asks for little width). */
		void setEllipsize(bool on) { _ellipsize = on; InvalidateBestSize(); Refresh(); }
	protected:
		wxSize DoGetBestClientSize() const override;
		void paint(wxGraphicsContext* gc, const wxSize& size) override;
	private:
		wxString _text;
		Kind     _kind;
		bool     _ellipsize = false;
		std::function<wxColour()> _colour;
		wxFont _font() const;
	};

	/*!
	 * \brief Lays out again the windows holding w, up to its scrolled page (or notebook page), after w changed
	 * size (a label of more lines, Show / Hide): a page that keeps its size does not do it by itself.
	 */
	void relayout(wxWindow* w);

	/*!
	 * \brief A rounded card (a panel): put controls in it with its sizer - body() is that sizer, under the
	 * optional title. Its background is the palette's card colour, so plain labels in it match.
	 */
	class Card : public wxPanel {
	public:
		explicit Card(wxWindow* parent, const wxString& title = wxString(), bool selectable = false);
		/*! \brief The sizer for the card's content (inside the padding, under the title). */
		wxBoxSizer* body() const { return _body; }
		void setTitle(const wxString& title);
		/*! \brief A selected card has the accent border; a selectable card sends wxEVT_BUTTON on click. */
		void setSelected(bool selected) { _selected = selected; Refresh(); }
		bool selected() const { return _selected; }
	private:
		Text*       _title = nullptr;
		wxBoxSizer* _body = nullptr;
		bool        _selected = false, _hover = false;
	};

	/*! \brief Cards in rows of equal width: as many columns as fit at the widest child's minimum width,
	 *  all the same width; give it the container's width with setWidth() (e.g. on wxEVT_SIZE). */
	class EqualGridSizer : public wxSizer {
	public:
		explicit EqualGridSizer(int gap) : _gap(gap) {}
		void setWidth(int width) { _width = width; }
		wxSize CalcMin() override;
		void RepositionChildren(const wxSize& minSize) override;
	private:
		int _gap, _width = 0;
		int _layout(int width, bool apply);
	};
}
