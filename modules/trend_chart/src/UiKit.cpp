/*
 * Copyright (C) 2026 Fation Coga. All rights reserved.
 * This file is part of Peltier Controller - licensed software; the source code is not distributed (see LICENSE.txt).
 */

/*!
 * \file UiKit.cpp
 * \brief Implementation of UiKit.h.
 */

#include "UiKit.h"

#include <wx/menuitem.h>

#include <wx/app.h>
#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/clipbrd.h>
#include <wx/combobox.h>
#include <wx/dcbuffer.h>
#include <wx/dialog.h>
#include <wx/eventfilter.h>
#include <wx/listbox.h>
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/radiobut.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/simplebook.h>
#include <wx/spinctrl.h>
#include <wx/splitter.h>
#include <wx/statbmp.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/thread.h>
#include <wx/toplevel.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

namespace UiKit {

namespace {
	Kind g_startup = Kind::Light;
	Kind g_kind = Kind::Light;
	std::map<const wxWindow*, Kind> g_previews; // top-level windows painted in another theme (setPreview)
	const Palette* g_painting = nullptr;        // the palette of the window being painted, if it is a preview (PaletteScope)
	bool g_switched = false; // a live switch happened: every window follows it, also in Light / Dark
	wxIconBundle g_icons;

	const wxColour kDarkBackground(30, 30, 30);
	const wxColour kDarkForeground(220, 220, 220);

	// Slate grey with a blue accent / blue-grey night (the Reactor Control cockpit palette)
	const Palette kCloud{
		wxColour(0xf3, 0xf5, 0xf7), wxColour(0xff, 0xff, 0xff), wxColour(0x17, 0x20, 0x2a), wxColour(0x5b, 0x68, 0x76), wxColour(0xd6, 0xdd, 0xe4),
		wxColour(0x1f, 0x7a, 0x4d), wxColour(0xa3, 0x5f, 0x00), wxColour(0xb3, 0x12, 0x2a), wxColour(0x24, 0x59, 0xa6), wxColour(0x7c, 0x87, 0x92),
		wxColour(0xe9, 0xed, 0xf1), wxColour(0xff, 0xff, 0xff), wxColour(0xc9, 0xd1, 0xd9) };
	const Palette kMidnight{
		wxColour(0x11, 0x16, 0x1c), wxColour(0x18, 0x20, 0x29), wxColour(0xe4, 0xe9, 0xee), wxColour(0x9a, 0xa7, 0xb4), wxColour(0x2b, 0x36, 0x42),
		wxColour(0x4c, 0xc3, 0x8a), wxColour(0xf0, 0xa4, 0x3a), wxColour(0xff, 0x6b, 0x7f), wxColour(0x7a, 0xa7, 0xff), wxColour(0x7f, 0x8b, 0x97),
		wxColour(0x1d, 0x26, 0x31), wxColour(0x23, 0x2e, 0x3a), wxColour(0x33, 0x41, 0x4f) };

	//! HSL (hue 0-360, saturation and lightness 0-1) to a colour.
	wxColour hsl(double h, double s, double l) {
		auto f = [h, s, l](double n) {
			const double k = std::fmod(n + h / 30.0, 12.0);
			const double a = s * std::min(l, 1.0 - l);
			return static_cast<unsigned char>(std::lround(255.0 * (l - a * std::max(-1.0, std::min({ k - 3.0, 9.0 - k, 1.0 })))));
		};
		return wxColour(f(0), f(8), f(4));
	}

	/*! A light colour tone: soft surfaces tinted with `hue`, dark tinted text, an accent of the colour;
	 *  the status colours of Cloud (they keep their meaning in every light theme). */
	Palette lightTone(double hue, double tint, double accentHue, double accentSat, double accentLight) {
		Palette p = kCloud;
		p.bg = hsl(hue, tint, 0.965);
		p.surf = hsl(hue, tint, 0.925);
		p.surf2 = hsl(hue, tint * 1.2, 0.99);
		p.surfLine = hsl(hue, tint * 0.8, 0.80);
		p.line = hsl(hue, tint * 0.8, 0.86);
		p.ink = hsl(hue, 0.30, 0.13);
		p.muted = hsl(hue, 0.14, 0.40);
		p.info = hsl(accentHue, accentSat, accentLight);
		return p;
	}

	/*! A dark colour tone: deep surfaces tinted with `hue`, light text, a bright accent of the colour;
	 *  the status colours of Midnight. */
	Palette darkTone(double hue, double tint, double accentHue, double accentSat, double accentLight) {
		Palette p = kMidnight;
		p.bg = hsl(hue, tint, 0.075);
		p.paper = hsl(hue, tint, 0.105);
		p.surf = hsl(hue, tint, 0.135);
		p.surf2 = hsl(hue, tint * 0.9, 0.165);
		p.surfLine = hsl(hue, tint * 0.75, 0.25);
		p.line = hsl(hue, tint * 0.8, 0.20);
		p.ink = hsl(hue, 0.18, 0.91);
		p.muted = hsl(hue, 0.12, 0.66);
		p.info = hsl(accentHue, accentSat, accentLight);
		return p;
	}

	//! Every theme's palette, by Kind (Light shares Cloud's colours, Dark Midnight's - for the controls).
	const std::vector<Palette>& palettes() {
		static const std::vector<Palette> all = {
			kCloud, kMidnight, kCloud, kMidnight,
			lightTone(145, 0.30, 150, 0.60, 0.30), darkTone(150, 0.28, 145, 0.50, 0.62), // green: Mint / Forest
			lightTone(30, 0.70, 24, 0.85, 0.42), darkTone(24, 0.30, 30, 0.90, 0.64),     // orange: Apricot / Ember
			lightTone(335, 0.55, 330, 0.60, 0.45), darkTone(325, 0.26, 330, 0.75, 0.74), // pink: Blossom / Mulberry
			lightTone(350, 0.35, 345, 0.62, 0.32), darkTone(345, 0.30, 350, 0.55, 0.68), // bordeaux: Rosewood / Merlot
			lightTone(185, 0.38, 188, 0.75, 0.30), darkTone(190, 0.32, 182, 0.60, 0.58), // teal: Lagoon / Abyss
			lightTone(262, 0.42, 262, 0.48, 0.48), darkTone(270, 0.24, 265, 0.70, 0.76), // lavender: Lavender / Plum
		};
		return all;
	}

	struct KindInfo { const char* key; const char* shortName; const char* display; };
	const KindInfo kInfo[] = {
		{ "light", "Light", "Light" }, { "dark", "Dark", "Dark" },
		{ "cloud", "Cloud", "Cloud (light grey)" }, { "midnight", "Midnight", "Midnight (dark blue)" },
		{ "mint", "Mint", "Mint (light green)" }, { "forest", "Forest", "Forest (dark green)" },
		{ "apricot", "Apricot", "Apricot (light orange)" }, { "ember", "Ember", "Ember (dark orange)" },
		{ "blossom", "Blossom", "Blossom (light pink)" }, { "mulberry", "Mulberry", "Mulberry (dark pink)" },
		{ "rosewood", "Rosewood", "Rosewood (light bordeaux)" }, { "merlot", "Merlot", "Merlot (dark bordeaux)" },
		{ "lagoon", "Lagoon", "Lagoon (light teal)" }, { "abyss", "Abyss", "Abyss (dark teal)" },
		{ "lavender", "Lavender", "Lavender (light lavender)" }, { "plum", "Plum", "Plum (dark lavender)" },
	};
	static_assert(sizeof(kInfo) / sizeof(kInfo[0]) == static_cast<size_t>(Kind::Count), "one entry per Kind");
	size_t index(Kind k) { return std::min(static_cast<size_t>(k), static_cast<size_t>(Kind::Count) - 1); }

	const wxColour& transparent() { static const wxColour c(0, 0, 0, 0); return c; }

	//! A text colour nobody chose on purpose: unset, a system / theme default, or any palette's ink.
	bool isDefaultText(const wxColour& c) {
		if (!c.IsOk()) return true;
		const wxColour defaults[] = { kDarkForeground, *wxBLACK, *wxWHITE };
		for (const wxColour& d : defaults) if (c == d) return true;
		for (const Palette& p : palettes()) if (c == p.ink) return true;
		return c == wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT) || c == wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT);
	}

	//! Cloud / Midnight: panels on `panel`, inputs recessed, labels on their parent's colour, cards on the card colour.
	void applyPalette(wxWindow* win, Kind k, const Palette& p, const wxColour& panel) {
		if (dynamic_cast<Painted*>(win)) return; // draws itself
		if (dynamic_cast<Card*>(win)) {
			win->SetBackgroundColour(p.surf2);
			win->SetForegroundColour(p.ink);
			for (wxWindow* child : win->GetChildren()) if (!child->IsTopLevel()) applyPalette(child, k, p, p.surf2);
			win->Refresh();
			return;
		}
		// The system draws these: forced colours would hide their disabled look
		const bool native = wxDynamicCast(win, wxButton) || wxDynamicCast(win, wxCheckBox) || wxDynamicCast(win, wxRadioButton)
			|| wxDynamicCast(win, wxChoice) || win->GetClassInfo()->GetClassName() == wxString("wxDatePickerCtrl");
		const bool input = wxDynamicCast(win, wxTextCtrl) || wxDynamicCast(win, wxSpinCtrl) || wxDynamicCast(win, wxSpinCtrlDouble)
			|| wxDynamicCast(win, wxComboBox) || wxDynamicCast(win, wxListBox) || wxDynamicCast(win, wxListCtrl);
		const bool surface = wxDynamicCast(win, wxTopLevelWindow) || wxDynamicCast(win, wxPanel) || wxDynamicCast(win, wxScrolledWindow)
			|| wxDynamicCast(win, wxNotebook) || wxDynamicCast(win, wxSimplebook) || wxDynamicCast(win, wxSplitterWindow) || wxDynamicCast(win, wxStaticBox);
		const bool label = wxDynamicCast(win, wxStaticText) != nullptr;
		if (!native && (input || surface || label)) {
			if (input) win->SetBackgroundColour(isDark(k) ? p.paper : p.surf2);
			else if (surface) win->SetBackgroundColour(panel);
			else win->SetBackgroundColour(win->GetParent() ? win->GetParent()->GetBackgroundColour() : panel);
			if (isDefaultText(win->GetForegroundColour())) win->SetForegroundColour(p.ink);
			win->Refresh();
		}
		// Not inside a list's own header / a combo's popup: their parts are native
		if (wxDynamicCast(win, wxListCtrl) || wxDynamicCast(win, wxComboBox) || wxDynamicCast(win, wxSpinCtrlDouble)) return;
		for (wxWindow* child : win->GetChildren()) if (!child->IsTopLevel()) applyPalette(child, k, p, panel);
	}

	//! Light / Dark: plain dark colours, or back to the system's (explicit light ones when started dark).
	void applyPlain(wxWindow* win, bool dark) {
		if (dynamic_cast<Card*>(win)) {
			win->SetBackgroundColour(palette(dark ? Kind::Dark : Kind::Light).surf2);
			win->SetForegroundColour(palette(dark ? Kind::Dark : Kind::Light).ink);
		}
		else if (dark) {
			// on a card: the card's colour (inputs stay plain dark)
			const bool onCard = dynamic_cast<Card*>(win->GetParent()) && !wxDynamicCast(win, wxTextCtrl) && !wxDynamicCast(win, wxListBox)
				&& !wxDynamicCast(win, wxComboBox) && !wxDynamicCast(win, wxListCtrl);
			win->SetBackgroundColour(onCard ? win->GetParent()->GetBackgroundColour() : kDarkBackground);
			win->SetForegroundColour(kDarkForeground);
		}
		else if (!isDark(g_startup)) {
			win->SetBackgroundColour(wxNullColour);
			win->SetForegroundColour(wxNullColour);
		}
		else {
			// Started dark: the platform "default" is still dark then - use explicit light colours.
			const bool isInput = wxDynamicCast(win, wxTextCtrl) || wxDynamicCast(win, wxListBox) ||
				wxDynamicCast(win, wxChoice) || wxDynamicCast(win, wxComboBox) || wxDynamicCast(win, wxListCtrl);
			win->SetBackgroundColour(isInput ? *wxWHITE : wxColour(240, 240, 240));
			win->SetForegroundColour(*wxBLACK);
		}
		for (wxWindow* child : win->GetChildren()) if (!child->IsTopLevel()) applyPlain(child, dark);
		win->Refresh();
	}

	//! Every frame / dialog: the icon and the theme as it is shown.
	class ShowFilter : public wxEventFilter {
	public:
		int FilterEvent(wxEvent& event) override {
			if (event.GetEventType() == wxEVT_SHOW && static_cast<wxShowEvent&>(event).IsShown()) {
				if (auto* tlw = wxDynamicCast(event.GetEventObject(), wxTopLevelWindow)) {
					if (g_icons.IsOk() && tlw->GetIcons().IsEmpty()) tlw->SetIcons(g_icons);
					if (const auto p = g_previews.find(tlw); p != g_previews.end()) applyColours(tlw, p->second);
					else if (colouredWindows(g_kind) || g_switched || g_kind == Kind::Dark) applyColours(tlw, g_kind);
				}
			}
			return Event_Skip;
		}
	};
}

// --- Setup ----------------------------------------------------------------------------------------

void init(Kind k) {
	g_startup = g_kind = k;
#if wxCHECK_VERSION(3, 3, 0)
	if (wxTheApp) wxTheApp->SetAppearance(isDark(k) ? wxApp::Appearance::Dark : wxApp::Appearance::Light);
#endif
	static ShowFilter filter; // lives as long as the program
	static bool added = false;
	if (!added) { wxEvtHandler::AddFilter(&filter); added = true; }
}

bool switchTo(Kind k) {
	bool nativeSwitched = false;
#if wxCHECK_VERSION(3, 3, 4)
	// Up to 3.3.3 SetAppearance() refuses once a window exists (CannotChange); 3.3.4 switches live.
	nativeSwitched = wxTheApp->SetAppearance(isDark(k) ? wxApp::Appearance::Dark : wxApp::Appearance::Light) == wxApp::AppearanceResult::Ok;
#endif
	g_kind = k;
	g_switched = true;
	for (wxWindow* tlw : wxTopLevelWindows) { applyColours(tlw, k); tlw->Refresh(); }
	return nativeSwitched;
}

Kind kind() { return g_kind; }
Kind startupKind() { return g_startup; }
bool isDark(Kind k) { return static_cast<int>(index(k)) % 2 == 1; } // the Kinds go light, dark, light, dark...
bool isDark() { return isDark(g_kind); }
bool colouredWindows(Kind k) { return k != Kind::Light && k != Kind::Dark; }
const Palette& palette(Kind k) { return palettes()[index(k)]; }
const Palette& pal() { return g_painting ? *g_painting : palette(g_kind); }

void setPreview(wxWindow* tlw, Kind k) {
	if (!tlw) return;
	g_previews[tlw] = k;
	applyColours(tlw, k);
	tlw->Refresh();
}

void endPreview(wxWindow* tlw) { g_previews.erase(tlw); }

PaletteScope::PaletteScope(wxWindow* win) : _before(g_painting) {
	if (g_previews.empty() || !win) return;
	const auto p = g_previews.find(wxGetTopLevelParent(win));
	if (p != g_previews.end()) g_painting = &palette(p->second);
}

PaletteScope::~PaletteScope() { g_painting = _before; }
wxColour dialogSurface() { return isDark() ? pal().surf2 : pal().surf; }

std::vector<Kind> lightKinds() {
	std::vector<Kind> out;
	for (int i = 0; i < static_cast<int>(Kind::Count); i += 2) out.push_back(static_cast<Kind>(i));
	return out;
}

std::vector<Kind> darkKinds() {
	std::vector<Kind> out;
	for (int i = 1; i < static_cast<int>(Kind::Count); i += 2) out.push_back(static_cast<Kind>(i));
	return out;
}

const char* displayName(Kind k) { return kInfo[index(k)].display; }
const char* shortName(Kind k) { return kInfo[index(k)].shortName; }
const char* name(Kind k) { return kInfo[index(k)].key; }

Kind fromName(const std::string& n) {
	for (size_t i = 0; i < static_cast<size_t>(Kind::Count); ++i) if (n == kInfo[i].key) return static_cast<Kind>(i);
	return Kind::Light;
}

void setAppIcon(const wxIconBundle& icons) { g_icons = icons; }

void applyColours(wxWindow* win) { applyColours(win, g_kind); }

void applyColours(wxWindow* win, Kind k) {
	if (!win) return;
	if (colouredWindows(k)) applyPalette(win, k, palette(k), isDark(k) ? palette(k).surf2 : palette(k).surf);
	else applyPlain(win, k == Kind::Dark);
}

int messageBox(const wxString& message, const wxString& caption, long style, wxWindow* parent, int x, int y) {
	if (!colouredWindows(g_kind) || !wxIsMainThread() || !wxTheApp) return wxMessageBox(message, caption, style, parent, x, y);
	const wxString title = caption.empty() ? wxTheApp->GetAppDisplayName() : caption;
	wxDialog dlg(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | (style & wxSTAY_ON_TOP));
	wxBoxSizer* v = new wxBoxSizer(wxVERTICAL);
	wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);

	const bool yesNo = (style & wxYES_NO) != 0;
	wxArtID art = yesNo ? wxART_QUESTION : wxART_INFORMATION;
	if (style & wxICON_ERROR) art = wxART_ERROR;
	else if (style & wxICON_WARNING) art = wxART_WARNING;
	else if (style & wxICON_QUESTION) art = wxART_QUESTION;
	else if (style & wxICON_INFORMATION) art = wxART_INFORMATION;
	if (!(style & wxICON_NONE) || (style & (wxICON_ERROR | wxICON_WARNING | wxICON_QUESTION | wxICON_INFORMATION))) {
		const wxBitmap icon = wxArtProvider::GetBitmap(art, wxART_MESSAGE_BOX, dlg.FromDIP(wxSize(32, 32)));
		if (icon.IsOk()) row->Add(new wxStaticBitmap(&dlg, wxID_ANY, icon), 0, wxALIGN_TOP | wxRIGHT, dlg.FromDIP(14));
	}
	// A long text scrolls instead of making the box taller than the screen
	wxStaticText* text = new wxStaticText(&dlg, wxID_ANY, message);
	text->Wrap(dlg.FromDIP(520));
	const int maxH = wxGetDisplaySize().y * 55 / 100;
	if (text->GetBestSize().y > maxH) {
		text->Destroy();
		row->Add(new wxTextCtrl(&dlg, wxID_ANY, message, wxDefaultPosition, wxSize(dlg.FromDIP(600), maxH),
			wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxBORDER_NONE), 1, wxEXPAND);
	}
	else row->Add(text, 1, wxALIGN_CENTER_VERTICAL);
	v->Add(row, 1, wxEXPAND | wxALL, dlg.FromDIP(16));

	long buttons = style & (wxOK | wxCANCEL | wxYES_NO | wxHELP);
	if (!(buttons & (wxOK | wxYES_NO))) buttons |= wxOK;
	v->Add(dlg.CreateStdDialogButtonSizer(buttons), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, dlg.FromDIP(12));
	dlg.SetSizerAndFit(v);

	for (int id : { wxID_OK, wxID_CANCEL, wxID_YES, wxID_NO, wxID_HELP }) {
		if (wxWindow* b = dlg.FindWindow(id)) b->Bind(wxEVT_BUTTON, [&dlg, id](wxCommandEvent&) { dlg.EndModal(id); });
	}
	dlg.SetEscapeId((buttons & wxCANCEL) ? wxID_CANCEL : yesNo ? wxID_NO : wxID_OK);
	int focus = yesNo ? wxID_YES : wxID_OK;
	if ((style & wxCANCEL_DEFAULT) && (buttons & wxCANCEL)) focus = wxID_CANCEL;
	else if ((style & wxNO_DEFAULT) && yesNo) focus = wxID_NO;
	if (wxWindow* b = dlg.FindWindow(focus)) { b->SetFocus(); if (wxButton* btn = wxDynamicCast(b, wxButton)) btn->SetDefault(); }
	dlg.Bind(wxEVT_CHAR_HOOK, [title, message](wxKeyEvent& e) {
		if (e.GetKeyCode() == 'C' && e.ControlDown() && wxTheClipboard->Open()) {
			wxTheClipboard->SetData(new wxTextDataObject(title + "\n\n" + message));
			wxTheClipboard->Close();
			return;
		}
		e.Skip();
		});
	if (x != wxDefaultCoord && y != wxDefaultCoord) dlg.Move(x, y);
	else dlg.CentreOnParent();

	switch (dlg.ShowModal()) {
	case wxID_YES: return wxYES;
	case wxID_NO: return wxNO;
	case wxID_CANCEL: return wxCANCEL;
	case wxID_HELP: return wxHELP;
	default: return wxOK;
	}
}

// --- Drawing helpers --------------------------------------------------------------------------------

wxColour mix(const wxColour& a, const wxColour& b, double t) {
	auto m = [t](unsigned char x, unsigned char y) { return static_cast<unsigned char>(x + (y - x) * t); };
	return wxColour(m(a.Red(), b.Red()), m(a.Green(), b.Green()), m(a.Blue(), b.Blue()));
}

wxFont font(const wxFont& base, int delta, bool bold, bool mono) {
	wxFont f = base;
	if (mono) f = wxFont(wxFontInfo(base.GetPointSize()).Family(wxFONTFAMILY_TELETYPE));
	f.SetPointSize(std::max(6, base.GetPointSize() + delta));
	if (bold) f.SetWeight(wxFONTWEIGHT_BOLD);
	return f;
}

void roundRect(wxGraphicsContext* gc, const wxRect2DDouble& r, double radius, const wxColour& fill, const wxColour& border, double borderWidth) {
	gc->SetBrush(fill.IsOk() && fill.Alpha() > 0 ? gc->CreateBrush(wxBrush(fill)) : wxNullGraphicsBrush);
	if (border.IsOk() && border.Alpha() > 0 && borderWidth > 0) gc->SetPen(gc->CreatePen(wxGraphicsPenInfo(border, borderWidth)));
	else gc->SetPen(wxNullGraphicsPen);
	gc->DrawRoundedRectangle(r.m_x + borderWidth / 2, r.m_y + borderWidth / 2, r.m_width - borderWidth, r.m_height - borderWidth, radius);
}

wxString upper(const wxString& text) {
	// wxString::Upper() maps only A...Z in the "C" locale the program runs in: the Latin-1 / Latin Extended-A letters,
	// Greek and Cyrillic are mapped here.
	wxString out;
	out.reserve(text.length());
	for (wxUniChar ch : text) {
		const unsigned c = ch.GetValue();
		unsigned u = c;
		if (c >= 'a' && c <= 'z') u = c - 0x20;
		else if (c >= 0xE0 && c <= 0xFE && c != 0xF7) u = c - 0x20;
		else if (c == 0xFF) u = 0x178;
		else if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) u = c & ~1u;
		else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) u = (c % 2 == 0) ? c - 1 : c;
		else if (c >= 0x3B1 && c <= 0x3C9) u = c == 0x3C2 ? 0x3A3 : c - 0x20;
		else if (c >= 0x430 && c <= 0x44F) u = c - 0x20;
		else if (c >= 0x450 && c <= 0x45F) u = c - 0x50;
		out += wxUniChar(u);
	}
	return out;
}

wxString fitText(wxGraphicsContext* gc, const wxString& text, double maxWidth) {
	double w, h;
	gc->GetTextExtent(text, &w, &h);
	if (w <= maxWidth) return text;
	const wxString ell(L"\u2026");
	size_t lo = 0, hi = text.length(); // the longest prefix that fits with the ellipsis
	while (lo < hi) {
		const size_t mid = (lo + hi + 1) / 2;
		gc->GetTextExtent(text.Left(mid) + ell, &w, &h);
		if (w <= maxWidth) lo = mid; else hi = mid - 1;
	}
	return lo == 0 ? wxString() : text.Left(lo).Trim() + ell;
}

namespace {
	void sendButton(wxWindow* w, int index = 0) {
		wxCommandEvent ev(wxEVT_BUTTON, w->GetId());
		ev.SetEventObject(w);
		ev.SetInt(index);
		w->ProcessWindowEvent(ev);
	}
}

// --- Painted --------------------------------------------------------------------------------------

Painted::Painted(wxWindow* parent, std::function<wxColour()> surface)
	: wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE), _surface(std::move(surface)) {
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	Bind(wxEVT_PAINT, &Painted::_onPaint, this);
}

wxColour Painted::surface() const {
	if (_surface) return _surface();
	return GetParent() ? GetParent()->GetBackgroundColour() : pal().surf2;
}

void Painted::_onPaint(wxPaintEvent&) {
	PaletteScope scope(this); // a preview window's own theme
	wxAutoBufferedPaintDC dc(this);
	dc.SetBackground(wxBrush(surface()));
	dc.Clear();
	std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
	if (!gc) return;
	gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);
	paint(gc.get(), GetClientSize());
}

// --- Button ---------------------------------------------------------------------------------------

Button::Button(wxWindow* parent, const wxString& label, Style style, int pointDelta, std::function<wxColour()> surface)
	: Painted(parent, std::move(surface)), _label(wxStripMenuCodes(label, wxStrip_Mnemonics)), _style(style) {
	// (labels may carry a "&" keyboard mnemonic, as for a wxButton: not drawn here)
	SetFont(font(parent->GetFont(), pointDelta, style != Style::Ghost));
	SetCursor(wxCursor(wxCURSOR_HAND));
	Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) { _hover = true; Refresh(); });
	Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) { _hover = false; _pressed = false; Refresh(); });
	Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent&) { if (IsEnabled()) { _pressed = true; SetFocus(); Refresh(); } });
	Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { if (IsEnabled()) { _pressed = true; Refresh(); } });
	Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& e) {
		const bool fire = _pressed && GetClientRect().Contains(e.GetPosition());
		_pressed = false;
		Refresh();
		if (fire) _fire();
		});
	Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& e) {
		if (e.GetKeyCode() == WXK_RETURN || e.GetKeyCode() == WXK_SPACE || e.GetKeyCode() == WXK_NUMPAD_ENTER) _fire();
		else e.Skip();
		});
	Bind(wxEVT_SET_FOCUS, [this](wxFocusEvent& e) { Refresh(); e.Skip(); });
	Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) { Refresh(); e.Skip(); });
}

void Button::_fire() { if (IsEnabled()) sendButton(this); }

void Button::SetLabel(const wxString& raw) {
	const wxString label = wxStripMenuCodes(raw, wxStrip_Mnemonics);
	if (label == _label) return;
	_label = label;
	InvalidateBestSize();
	Refresh();
}

bool Button::Enable(bool enable) {
	const bool changed = wxWindow::Enable(enable);
	if (changed) Refresh();
	return changed;
}

wxSize Button::DoGetBestClientSize() const {
	int w = 0, h = 0;
	GetTextExtent(_label, &w, &h);
	if (!_minLabel.empty()) { int mw = 0, mh = 0; GetTextExtent(_minLabel, &mw, &mh); w = std::max(w, mw); }
	return wxSize(w + FromDIP(20), h + FromDIP(10));
}

void Button::paint(wxGraphicsContext* gc, const wxSize& size) {
	const Palette& p = pal();
	const wxColour under = surface();
	wxColour fill, border, text;
	switch (_style) {
	case Style::Danger:  fill = isDark() ? wxColour(0xe0, 0x3e, 0x52) : wxColour(0xc8, 0x1e, 0x32); border = fill; text = *wxWHITE; break;
	case Style::Success: fill = isDark() ? wxColour(0x2e, 0x9e, 0x68) : wxColour(0x1f, 0x7a, 0x4d); border = fill; text = *wxWHITE; break;
	case Style::Accent:  fill = p.info; border = fill; text = isDark() ? wxColour(0x11, 0x16, 0x1c) : *wxWHITE; break;
	case Style::Ghost:   fill = transparent(); border = p.surfLine; text = p.ink; break;
	default:             fill = p.surf; border = p.surfLine; text = p.ink; break;
	}
	if (!IsEnabled()) {
		if (fill.Alpha() > 0) fill = mix(fill, under, 0.55);
		border = mix(border, under, 0.5);
		text = mix(text, under, 0.45);
	}
	else if (_pressed) fill = fill.Alpha() > 0 ? mix(fill, *wxBLACK, 0.18) : mix(under, *wxBLACK, 0.1);
	else if (_hover) fill = fill.Alpha() > 0 ? mix(fill, *wxWHITE, 0.12) : mix(under, p.ink, 0.08);
	roundRect(gc, wxRect2DDouble(0, 0, size.x, size.y), FromDIP(5), fill, HasFocus() ? p.info : border, HasFocus() ? 2.0 : 1.0);
	gc->SetFont(GetFont(), text);
	double w, h;
	gc->GetTextExtent(_label, &w, &h);
	gc->DrawText(_label, (size.x - w) / 2, (size.y - h) / 2);
}

// --- Chip -----------------------------------------------------------------------------------------

namespace {
	wxString chipIcon(Chip::State s) {
		switch (s) {
		case Chip::State::Ok:   return wxString(L"\u2713 ");
		case Chip::State::Bad:  return wxString(L"\u2715 ");
		case Chip::State::Warn: return wxString("! ");
		case Chip::State::Rec:  return wxString(L"\u25CF ");
		default:                return wxString(L"\u25CB ");
		}
	}
}

Chip::Chip(wxWindow* parent, const wxString& text, State state, bool clickable, std::function<wxColour()> surface)
	: Painted(parent, std::move(surface)), _text(text), _state(state) {
	SetFont(font(parent->GetFont(), -1, true));
	if (clickable) {
		SetCursor(wxCursor(wxCURSOR_HAND));
		Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { sendButton(this); });
	}
}

void Chip::set(const wxString& text, State state) {
	if (text == _text && state == _state) return;
	_text = text;
	_state = state;
	InvalidateBestSize();
	Refresh();
	if (GetParent()) GetParent()->Layout();
}

wxSize Chip::DoGetBestClientSize() const {
	int w = 0, h = 0;
	GetTextExtent(chipIcon(_state) + _text, &w, &h);
	return wxSize(w + FromDIP(20), h + FromDIP(8));
}

void Chip::paint(wxGraphicsContext* gc, const wxSize& size) {
	const Palette& p = pal();
	const wxColour c = _state == State::Ok ? p.ok : _state == State::Warn ? p.warn : (_state == State::Bad || _state == State::Rec) ? p.bad : p.off;
	roundRect(gc, wxRect2DDouble(0, 0, size.x, size.y), size.y / 2.0, transparent(), c, 1.2);
	gc->SetFont(GetFont(), c);
	const wxString t = chipIcon(_state) + _text;
	double w, h;
	gc->GetTextExtent(t, &w, &h);
	gc->DrawText(t, (size.x - w) / 2, (size.y - h) / 2);
}

// --- Pill -----------------------------------------------------------------------------------------

Pill::Pill(wxWindow* parent, const wxString& text, Tone tone, std::function<wxColour()> surface)
	: Painted(parent, std::move(surface)), _text(text), _tone(tone) {
	SetFont(font(parent->GetFont(), -1, true));
	Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if (_click) _click(); });
}

void Pill::set(const wxString& text, Tone tone) {
	if (text == _text && tone == _tone) return;
	_text = text;
	_tone = tone;
	InvalidateBestSize();
	Refresh();
	if (GetParent()) GetParent()->Layout();
}

wxSize Pill::DoGetBestClientSize() const {
	int w = 0, h = 0;
	GetTextExtent(_text, &w, &h);
	return wxSize(w + FromDIP(16), h + FromDIP(6));
}

void Pill::paint(wxGraphicsContext* gc, const wxSize& size) {
	const Palette& p = pal();
	const wxColour c = _tone == Tone::On ? p.ok : _tone == Tone::Warn ? p.warn : _tone == Tone::Bad ? p.bad : p.off;
	roundRect(gc, wxRect2DDouble(0, 0, size.x, size.y), FromDIP(4), mix(surface(), c, 0.18), c, 1.0);
	gc->SetFont(GetFont(), c);
	double w, h;
	gc->GetTextExtent(_text, &w, &h);
	gc->DrawText(_text, (size.x - w) / 2, (size.y - h) / 2);
}

// --- Segmented ------------------------------------------------------------------------------------

Segmented::Segmented(wxWindow* parent, const std::vector<wxString>& items, std::function<wxColour()> surface)
	: Painted(parent, std::move(surface)), _items(items) {
	SetFont(font(parent->GetFont(), 0, true));
	SetCursor(wxCursor(wxCURSOR_HAND));
	Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& e) {
		if (_items.empty()) return;
		const int index = std::clamp(e.GetX() * static_cast<int>(_items.size()) / std::max(1, GetClientSize().x), 0, static_cast<int>(_items.size()) - 1);
		if (index == _sel) return;
		_sel = index;
		Refresh();
		sendButton(this, index);
		});
}

wxSize Segmented::DoGetBestClientSize() const {
	int widest = 0, h = 0;
	for (const wxString& s : _items) { int w = 0; GetTextExtent(s, &w, &h); widest = std::max(widest, w); }
	return wxSize((widest + FromDIP(22)) * static_cast<int>(std::max<size_t>(1, _items.size())), h + FromDIP(12));
}

void Segmented::paint(wxGraphicsContext* gc, const wxSize& size) {
	const Palette& p = pal();
	roundRect(gc, wxRect2DDouble(0, 0, size.x, size.y), FromDIP(5), p.surf, p.surfLine, 1.0);
	const double segW = static_cast<double>(size.x) / std::max<size_t>(1, _items.size());
	for (size_t i = 0; i < _items.size(); ++i) {
		const bool on = static_cast<int>(i) == _sel;
		if (on) roundRect(gc, wxRect2DDouble(i * segW + 2, 2, segW - 4, size.y - 4), FromDIP(4), p.info, transparent(), 0.0);
		gc->SetFont(GetFont(), on ? (isDark() ? wxColour(0x11, 0x16, 0x1c) : *wxWHITE) : p.muted);
		double w, h;
		gc->GetTextExtent(_items[i], &w, &h);
		gc->DrawText(_items[i], i * segW + (segW - w) / 2, (size.y - h) / 2);
	}
}

// --- Text -----------------------------------------------------------------------------------------

Text::Text(wxWindow* parent, const wxString& text, Kind kind, std::function<wxColour()> surface)
	: Painted(parent, std::move(surface)), _text(text), _kind(kind) {
	SetFont(_font());
}

wxFont Text::_font() const {
	const wxFont base = GetParent()->GetFont();
	switch (_kind) {
	case Kind::Label: return font(base, -1, true);
	case Kind::Bold:  return font(base, 1, true);
	case Kind::Big:   return font(base, 14, true);
	case Kind::Mono:  return font(base, 0, false, true);
	default:          return base;
	}
}

void Text::set(const wxString& text) {
	if (text == _text) return;
	_text = text;
	InvalidateBestSize();
	Refresh();
	if (GetParent()) GetParent()->Layout();
}

wxSize Text::DoGetBestClientSize() const {
	const wxString shown = _kind == Kind::Label ? upper(_text) : _text;
	int lines = 1;
	for (wxChar c : shown) if (c == '\n') ++lines;
	int w = 0, h = 0;
	GetTextExtent(shown.empty() ? wxString("Ag") : shown.BeforeFirst('\n'), &w, &h);
	if (_ellipsize) return wxSize(FromDIP(40), h * lines + FromDIP(1)); // takes the width it is given
	int maxW = w;
	wxString rest = shown.AfterFirst('\n');
	while (!rest.empty()) { int lw = 0, lh = 0; GetTextExtent(rest.BeforeFirst('\n'), &lw, &lh); maxW = std::max(maxW, lw); rest = rest.AfterFirst('\n'); }
	return wxSize(maxW + FromDIP(2), h * lines + FromDIP(1));
}

void Text::paint(wxGraphicsContext* gc, const wxSize& size) {
	const Palette& p = pal();
	gc->SetFont(GetFont(), _colour ? _colour() : (_kind == Kind::Label ? p.muted : p.ink));
	double y = 0;
	wxString t = _kind == Kind::Label ? upper(_text) : _text;
	while (true) {
		const wxString line = t.BeforeFirst('\n');
		double w, h;
		gc->GetTextExtent(line.empty() ? wxString("A") : line, &w, &h);
		gc->DrawText(_ellipsize ? fitText(gc, line, size.x) : line, 0, y);
		y += h;
		if (!t.Contains('\n')) break;
		t = t.AfterFirst('\n');
	}
}

// --- relayout -------------------------------------------------------------------------------------

void relayout(wxWindow* w) {
	if (!w) return;
	for (wxWindow* p = w->GetParent(); p && !p->IsTopLevel(); p = p->GetParent()) {
		p->Layout();
		if (auto* sw = dynamic_cast<wxScrolledWindow*>(p)) { sw->FitInside(); sw->Refresh(); break; }
		if (dynamic_cast<wxBookCtrlBase*>(p->GetParent())) { p->Refresh(); break; }   // a notebook page
	}
}

// --- Card -----------------------------------------------------------------------------------------

Card::Card(wxWindow* parent, const wxString& title, bool selectable) : wxPanel(parent, wxID_ANY) {
	SetBackgroundStyle(wxBG_STYLE_PAINT);
	SetBackgroundColour(pal().surf2);
	Bind(wxEVT_SIZE, [this](wxSizeEvent& e) { Refresh(false); e.Skip(); }); // painted: all of it again (no stale edges)
	Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
		PaletteScope scope(this); // a preview window's own theme
		wxAutoBufferedPaintDC dc(this);
		const Palette& p = pal();
		if (GetBackgroundColour() != p.surf2) SetBackgroundColour(p.surf2); // the theme changed: plain children follow
		dc.SetBackground(wxBrush(GetParent() ? GetParent()->GetBackgroundColour() : p.surf));
		dc.Clear();
		std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
		if (!gc) return;
		const wxSize sz = GetClientSize();
		const wxColour border = _selected ? p.info : _hover ? mix(p.surfLine, p.info, 0.5) : p.surfLine;
		roundRect(gc.get(), wxRect2DDouble(0, 0, sz.x, sz.y), FromDIP(8), p.surf2, border, _selected ? 2.0 : 1.0);
		});
	wxBoxSizer* outer = new wxBoxSizer(wxVERTICAL);
	if (!title.empty()) {
		_title = new Text(this, title, Text::Kind::Bold);
		outer->Add(_title, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
	}
	_body = new wxBoxSizer(wxVERTICAL);
	outer->Add(_body, 1, wxEXPAND | wxALL, FromDIP(12));
	SetSizer(outer);
	if (selectable) {
		SetCursor(wxCursor(wxCURSOR_HAND));
		Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) { _hover = true; Refresh(); });
		Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent& e) { if (!GetClientRect().Contains(e.GetPosition())) { _hover = false; Refresh(); } });
		Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { sendButton(this); });
	}
}

void Card::setTitle(const wxString& title) {
	if (_title) _title->set(title);
}

// --- EqualGridSizer -------------------------------------------------------------------------------

int EqualGridSizer::_layout(int width, bool apply) {
	std::vector<wxSizerItem*> items;
	int minW = 1;
	for (wxSizerItem* it : GetChildren()) if (it->IsShown()) { items.push_back(it); minW = std::max(minW, it->CalcMin().x); }
	if (items.empty()) return 0;
	const int inner = std::max(minW, width - 2 * _gap);
	const int cols = std::clamp((inner + _gap) / (minW + _gap), 1, static_cast<int>(items.size()));
	const int w = (inner - _gap * (cols - 1)) / cols;
	const wxPoint origin = apply ? GetPosition() : wxPoint();
	int y = _gap;
	for (size_t r = 0; r < items.size(); r += cols) {
		int rowH = 0;
		for (size_t i = r; i < std::min(items.size(), r + cols); ++i) rowH = std::max(rowH, items[i]->CalcMin().y);
		if (apply) for (size_t i = r; i < std::min(items.size(), r + cols); ++i)
			items[i]->SetDimension(origin + wxPoint(_gap + static_cast<int>(i - r) * (w + _gap), y), wxSize(w, rowH));
		y += rowH + _gap;
	}
	return y;
}

wxSize EqualGridSizer::CalcMin() {
	int minW = 1;
	for (wxSizerItem* it : GetChildren()) if (it->IsShown()) minW = std::max(minW, it->CalcMin().x);
	return wxSize(minW + 2 * _gap, _layout(_width > 0 ? _width : minW + 2 * _gap, false));
}

void EqualGridSizer::RepositionChildren(const wxSize&) { _layout(GetSize().x, true); }

} // namespace UiKit
