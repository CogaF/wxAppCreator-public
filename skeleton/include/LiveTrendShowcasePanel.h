#pragma once

// Configurable Live Trend showcase panel for ModuleShowcaseTabs.h (when wxGraph is enabled).
// Lets the user toggle channels, pick waveforms (Sine, Cosine, Square/PWM, Triangle, Sawtooth,
// Two-Tone Harmonic, Damped Sine, Sine+Ripple, DC+Noise), tweak live parameters (Peak, Offset,
// Freq Hz, Duty %, Phase deg, Aux/Harm/Decay, Noise RMS), and vary Timer ms / dt / Pts per tick
// to stress-test GUI refresh rate, FFT spectrum, and Math/Derived channels.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dcbuffer.h>
#include <wx/frame.h>
#include <wx/graphics.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/splitter.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/time.h>
#include <wx/timer.h>
#include <wx/wrapsizer.h>

#include <wxGraph/GraphViewPanel.h>
#include <wxGraph/TrendChart.h>

#if !defined(LIBS_DEMO_STANDALONE) && __has_include("Log.h")
#include "Log.h"
#if __has_include("Trace.h")
#include "Trace.h"
#define LIVETREND_TRACE_ARGS(...) MGP_TRACE_ARGS(__VA_ARGS__)
#define LIVETREND_TRACE() MGP_TRACE()
#else
#define LIVETREND_TRACE_ARGS(...) ((void)0)
#define LIVETREND_TRACE() ((void)0)
#endif
#define LIVETREND_LOG_VERBOSE(msg) do { if (Log::isEnabled(LogLevel::Verbose)) Log::verbose(msg); } while (0)
#else
#define LIVETREND_TRACE_ARGS(...) ((void)0)
#define LIVETREND_TRACE() ((void)0)
#define LIVETREND_LOG_VERBOSE(msg) ((void)0)
#endif

namespace ModuleShowcase::LiveTrendUI {

	inline constexpr double kPi = 3.14159265358979323846;
	inline constexpr double kTwoPi = 6.28318530717958647692;

	enum class WaveKind {
		Sine = 0,
		Cosine,
		SquarePWM,
		Triangle,
		Sawtooth,
		TwoToneHarmonic,
		DampedSine,
		SineRipple,
		DcNoise
	};

	struct ChannelCfg {
		bool enabled = true;
		std::string id;
		std::string device;
		std::string name;
		std::string unit;
		bool rightAxis = false;
		wxColour color;
		WaveKind wave = WaveKind::Sine;
		double peak = 10.0;
		double offset = 0.0;
		double freqHz = 0.25;
		double dutyPct = 50.0;
		double phaseDeg = 0.0;
		double auxParam = 0.35; // harmonic weight / decay rate / ripple ratio
		double noiseRms = 0.0;
	};

	inline double parseDoubleSafe(const wxString& s, double fallback) {
		double v = 0.0;
		if (s.ToCDouble(&v) && std::isfinite(v)) return v;
		return fallback;
	}

	inline std::string fmtNum(double v) {
		std::ostringstream ss;
		ss << v;
		return ss.str();
	}

	inline double evalWaveform(const ChannelCfg& c, double t, std::mt19937& rng) {
		const double freq = (std::max)(0.0, c.freqHz);
		const double phaseRad = c.phaseDeg * (kPi / 180.0);
		const double phaseFracRaw = freq * t + (c.phaseDeg / 360.0);
		double phaseFrac = phaseFracRaw - std::floor(phaseFracRaw);
		if (phaseFrac < 0.0) phaseFrac += 1.0;
		const double duty = std::clamp(c.dutyPct, 1.0, 99.0) / 100.0;
		const double ang = kTwoPi * freq * t + phaseRad;

		double val = c.offset;
		switch (c.wave) {
		case WaveKind::Sine:
			val += c.peak * std::sin(ang);
			break;
		case WaveKind::Cosine:
			val += c.peak * std::cos(ang);
			break;
		case WaveKind::SquarePWM:
			val += (phaseFrac < duty ? c.peak : -c.peak);
			break;
		case WaveKind::Triangle: {
			double norm = 0.0;
			if (phaseFrac < duty) {
				norm = -1.0 + 2.0 * (phaseFrac / duty);
			} else {
				norm = 1.0 - 2.0 * ((phaseFrac - duty) / (1.0 - duty));
			}
			val += c.peak * norm;
			break;
		}
		case WaveKind::Sawtooth: {
			const double norm = (duty >= 0.5) ? (-1.0 + 2.0 * phaseFrac) : (1.0 - 2.0 * phaseFrac);
			val += c.peak * norm;
			break;
		}
		case WaveKind::TwoToneHarmonic: {
			const double hAmp = c.auxParam;
			val += c.peak * (std::sin(ang) + hAmp * std::sin(3.0 * ang) + 0.5 * hAmp * std::sin(5.0 * ang));
			break;
		}
		case WaveKind::DampedSine: {
			const double decay = (std::max)(0.0, c.auxParam);
			const double period = (freq > 1e-9) ? (1.0 / freq) : 1.0;
			const double tCycle = std::fmod((std::max)(0.0, t), period * 4.0);
			val += c.peak * std::exp(-decay * tCycle) * std::sin(ang);
			break;
		}
		case WaveKind::SineRipple: {
			const double ripple = c.auxParam;
			val += c.peak * (std::sin(ang) + ripple * std::sin(11.0 * ang));
			break;
		}
		case WaveKind::DcNoise:
			break;
		}
		if (c.noiseRms > 0.0) {
			std::normal_distribution<double> nd(0.0, c.noiseRms);
			val += nd(rng);
		}
		return val;
	}

	class LiveTelemetryStrip : public wxPanel {
	public:
		LiveTelemetryStrip(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY), accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(-1, FromDIP(24)));
			Bind(wxEVT_PAINT, &LiveTelemetryStrip::onPaint, this);
		}
		void updateMetrics(bool paused, double fpsHz, double ptsPerSec, uint64_t totalPts, double simTime,
			double sampleRateHz = 20.0, double maxFreqHz = 0.0) {
			paused_ = paused;
			fpsHz_ = fpsHz;
			ptsPerSec_ = ptsPerSec;
			totalPts_ = totalPts;
			simTime_ = simTime;
			sampleRateHz_ = sampleRateHz;
			maxFreqHz_ = maxFreqHz;
			Refresh();
		}
	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxColour bg = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const bool dark = ((bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000) < 128;
			dc.SetBackground(wxBrush(bg));
			dc.Clear();
			std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
			if (!gc) return;

			const wxSize sz = GetClientSize();
			const wxFont fnt = GetFont();
			wxFont boldFnt = fnt;
			boldFnt.MakeBold();

			const wxColour chipBg = dark ? wxColour(50, 55, 66) : wxColour(236, 240, 246);
			const wxColour border = dark ? wxColour(74, 80, 94) : wxColour(210, 218, 228);
			const wxColour ink = dark ? wxColour(234, 238, 245) : wxColour(28, 33, 41);
			const wxColour ok = dark ? wxColour(52, 211, 153) : wxColour(16, 148, 88);
			const wxColour warn = dark ? wxColour(251, 191, 36) : wxColour(190, 115, 10);
			const wxColour alert = dark ? wxColour(248, 113, 113) : wxColour(200, 38, 38);

			double x = 2.0;
			const double y = 2.0;
			const double h = (std::max)(18.0, static_cast<double>(sz.y) - 4.0);
			auto drawPill = [&](const wxString& txt, const wxColour& fg, const wxFont& f) {
				gc->SetFont(f, fg);
				double tw = 0, th = 0;
				gc->GetTextExtent(txt, &tw, &th);
				const double w = tw + 14.0;
				gc->SetBrush(wxBrush(chipBg));
				gc->SetPen(wxPen(border, 1.0));
				gc->DrawRoundedRectangle(x, y, w, h, h * 0.45);
				gc->DrawText(txt, x + 7.0, y + (h - th) * 0.5);
				x += w + 6.0;
			};

			drawPill(paused_ ? wxString("PAUSED") : wxString("LIVE"), paused_ ? warn : ok, boldFnt);
			drawPill(wxString::Format("UI: %.1f Hz", fpsHz_), accent_, fnt);
			drawPill(wxString::Format("Throughput: %.0f pts/s", ptsPerSec_), ink, fnt);
			drawPill(wxString::Format("Total: %llu pts", static_cast<unsigned long long>(totalPts_)), ink, fnt);
			drawPill(wxString::Format("t = %.2f s", simTime_), ink, fnt);
			drawPill(wxString::Format("fs = %.4g Hz", sampleRateHz_), ink, fnt);
			if (maxFreqHz_ > 0.0 && sampleRateHz_ > 0.0 && maxFreqHz_ >= 0.49 * sampleRateHz_) {
				drawPill(wxString::Format("ALIAS! %.3g Hz >= fs/2 (click Auto dt)", maxFreqHz_), alert, boldFnt);
			}
		}
		wxColour accent_;
		bool paused_ = false;
		double fpsHz_ = 0.0, ptsPerSec_ = 0.0, simTime_ = 0.0;
		double sampleRateHz_ = 20.0, maxFreqHz_ = 0.0;
		uint64_t totalPts_ = 0;
	};

	class LiveTrendShowcasePanel : public wxPanel {
	public:
		LiveTrendShowcasePanel(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY), accent_(accent), timer_(this), rng_(42) {
			initDefaults();

			auto* root = new wxBoxSizer(wxVERTICAL);

			// Row 1: Transport + Timing / GUI Stress controls (wraps cleanly on narrow windows)
			auto* topBar = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			pauseBtn_ = new wxButton(this, wxID_ANY, "Pause Live");
			auto* clearBtn = new wxButton(this, wxID_ANY, "Clear Data");
			toggleCfgBtn_ = new wxButton(this, wxID_ANY, "Hide Generator");

			auto* presetLbl = new wxStaticText(this, wxID_ANY, "Preset:");
			presetChoice_ = new wxChoice(this, wxID_ANY);
			presetChoice_->Append("Default 3-Ch (V / H / I)");
			presetChoice_->Append("FFT Multi-Harmonic (1+3+5 Hz)");
			presetChoice_->Append("PWM + Triangle Sweep");
			presetChoice_->Append("GUI Stress (16ms, 20 pts/tick)");
			presetChoice_->SetSelection(0);

			auto* rateLbl = new wxStaticText(this, wxID_ANY, "Refresh (ms):");
			timerSpin_ = new wxSpinCtrl(this, wxID_ANY, "100", wxDefaultPosition, wxSize(FromDIP(64), -1), wxSP_ARROW_KEYS, 5, 5000, 100);
			auto* dtLbl = new wxStaticText(this, wxID_ANY, "dt (s):");
			dtIn_ = new wxTextCtrl(this, wxID_ANY, "0.05", wxDefaultPosition, wxSize(FromDIP(58), -1));
			auto* autoDtBtn = new wxButton(this, wxID_ANY, "Auto dt");
			autoDtBtn->SetToolTip("Set dt = 1/(25 * max Freq) and adjust Pts/tick to match real-time rate and avoid Nyquist aliasing");
			auto* batchLbl = new wxStaticText(this, wxID_ANY, "Pts/tick:");
			batchSpin_ = new wxSpinCtrl(this, wxID_ANY, "1", wxDefaultPosition, wxSize(FromDIP(66), -1), wxSP_ARROW_KEYS, 1, 10000, 1);

			wallClockChk_ = new wxCheckBox(this, wxID_ANY, "Wall-Clock Strip");
			wallClockChk_->SetValue(true);
			wallClockChk_->SetToolTip("Top pane: Wall-Clock Strip (-8m..now, real wall time, detachable). Bottom pane: Simulation-Time Plot (t = s, zoom/cursors/Stats/Math/FFT).");

			topBar->Add(pauseBtn_, 0, wxRIGHT | wxBOTTOM, 4);
			topBar->Add(clearBtn, 0, wxRIGHT | wxBOTTOM, 4);
			topBar->Add(toggleCfgBtn_, 0, wxRIGHT | wxBOTTOM, 8);
			topBar->Add(presetLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 4);
			topBar->Add(presetChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 8);
			topBar->Add(rateLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 3);
			topBar->Add(timerSpin_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
			topBar->Add(dtLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 3);
			topBar->Add(dtIn_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 4);
			topBar->Add(autoDtBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 6);
			topBar->Add(batchLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 3);
			topBar->Add(batchSpin_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxBOTTOM, 8);
			topBar->Add(wallClockChk_, 0, wxALIGN_CENTER_VERTICAL | wxBOTTOM, 4);
			root->Add(topBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			telemetry_ = new LiveTelemetryStrip(this, accent_);
			root->Add(telemetry_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);

			// Row 2: Scrolled compact 4-channel live function generator editor
			cfgPanel_ = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHSCROLL | wxVSCROLL | wxBORDER_SIMPLE);
			auto* fg = new wxFlexGridSizer(11, 2, 5);
			fg->AddGrowableCol(1, 1);
			auto addHdr = [&](const wxString& txt) {
				auto* st = new wxStaticText(cfgPanel_, wxID_ANY, txt);
				st->SetFont(st->GetFont().Bold());
				fg->Add(st, 0, wxALIGN_CENTER_VERTICAL);
			};
			addHdr("On");
			addHdr("Channel");
			addHdr("Waveform");
			addHdr("Peak");
			addHdr("Offset");
			addHdr("Freq (Hz)");
			addHdr("Duty (%)");
			addHdr(L"Phase (\u00B0)");
			addHdr("Harm/Decay");
			addHdr("Noise");
			addHdr("Col");

			wxArrayString waveNames;
			waveNames.Add("Sine");
			waveNames.Add("Cosine");
			waveNames.Add("Square / PWM");
			waveNames.Add("Triangle");
			waveNames.Add("Sawtooth");
			waveNames.Add("Two-Tone Harm");
			waveNames.Add("Damped Sine");
			waveNames.Add("Sine + Ripple");
			waveNames.Add("DC + Noise");

			for (size_t i = 0; i < channels_.size(); ++i) {
				RowWidgets rw;
				rw.enabled = new wxCheckBox(cfgPanel_, wxID_ANY, "");
				rw.enabled->SetValue(channels_[i].enabled);
				fg->Add(rw.enabled, 0, wxALIGN_CENTER);

				rw.nameLbl = new wxStaticText(cfgPanel_, wxID_ANY,
					wxString::FromUTF8(channels_[i].device + " / " + channels_[i].name + " (" + channels_[i].unit + ")"));
				fg->Add(rw.nameLbl, 0, wxALIGN_CENTER_VERTICAL);

				rw.wave = new wxChoice(cfgPanel_, wxID_ANY, wxDefaultPosition, wxSize(FromDIP(115), -1), waveNames);
				rw.wave->SetSelection(static_cast<int>(channels_[i].wave));
				fg->Add(rw.wave, 0, wxALIGN_CENTER_VERTICAL);

				auto mkNum = [&](double v, int wDip) {
					return new wxTextCtrl(cfgPanel_, wxID_ANY, wxString::FromAscii(fmtNum(v).c_str()),
						wxDefaultPosition, wxSize(FromDIP(wDip), -1));
				};
				rw.peak = mkNum(channels_[i].peak, 50);
				rw.offset = mkNum(channels_[i].offset, 50);
				rw.freq = mkNum(channels_[i].freqHz, 52);
				rw.duty = mkNum(channels_[i].dutyPct, 44);
				rw.phase = mkNum(channels_[i].phaseDeg, 44);
				rw.aux = mkNum(channels_[i].auxParam, 50);
				rw.noise = mkNum(channels_[i].noiseRms, 48);

				fg->Add(rw.peak, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.offset, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.freq, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.duty, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.phase, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.aux, 0, wxALIGN_CENTER_VERTICAL);
				fg->Add(rw.noise, 0, wxALIGN_CENTER_VERTICAL);

				rw.swatch = new wxPanel(cfgPanel_, wxID_ANY, wxDefaultPosition, wxSize(FromDIP(18), FromDIP(16)));
				rw.swatch->SetBackgroundColour(channels_[i].color);
				fg->Add(rw.swatch, 0, wxALIGN_CENTER);

				const size_t idx = i;
				rw.enabled->Bind(wxEVT_CHECKBOX, [this, idx](wxCommandEvent&) { syncRowToConfig(idx, true); });
				rw.wave->Bind(wxEVT_CHOICE, [this, idx](wxCommandEvent&) { syncRowToConfig(idx, false); });
				for (wxTextCtrl* tcEdit : { rw.peak, rw.offset, rw.freq, rw.duty, rw.phase, rw.aux, rw.noise }) {
					tcEdit->Bind(wxEVT_TEXT, [this, idx](wxCommandEvent&) { syncRowToConfig(idx, false); });
				}
				rows_.push_back(rw);
			}
			auto* cfgWrap = new wxBoxSizer(wxVERTICAL);
			cfgWrap->Add(fg, 0, wxEXPAND | wxALL, 6);
			cfgPanel_->SetSizer(cfgWrap);
			cfgPanel_->SetScrollRate(FromDIP(10), FromDIP(10));
			cfgPanel_->FitInside();
			const wxSize cfgBest = cfgWrap->GetMinSize();
			cfgPanel_->SetMinSize(wxSize(-1, (std::min)(cfgBest.y + FromDIP(18), FromDIP(175))));
			root->Add(cfgPanel_, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 6);

			// Row 3: TrendChart (Wall-Clock -8m..now) + full interactive GraphViewPanel (Simulation Time t)
			split_ = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
			split_->SetMinimumPaneSize(FromDIP(110));
			split_->SetSashGravity(0.25);

			tc_ = new WxGraph::TrendChart(split_);
			tc_->SetToolTip("Wall-Clock Strip (-8m..now): real wall time trend. Click legend to toggle; right-click for window span or Show All.");
			gvLive_ = new WxGraph::GraphViewPanel(split_);
			for (size_t i = 0; i < channels_.size(); ++i) {
				auto* s = gvLive_->addSeries(channels_[i].device, channels_[i].name, channels_[i].unit, channels_[i].color);
				if (s) {
					s->setVisible(channels_[i].enabled);
					s->setMaxPoints(1000000);
				}
				series_[i] = s;
			}
			gvLive_->seriesList()->entriesChanged();
			gvLive_->canvas()->setFollowLatest(true, 15.0);
			gvLive_->refreshPlot();

			split_->SplitHorizontally(tc_, gvLive_, FromDIP(135));
			root->Add(split_, 1, wxEXPAND | wxALL, 4);
			SetSizer(root);

			// Bind transport + timer controls
			pauseBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				paused_ = !paused_;
				pauseBtn_->SetLabel(paused_ ? "Resume Live" : "Pause Live");
				LIVETREND_LOG_VERBOSE("LiveTrend: " + std::string(paused_ ? "paused" : "resumed") + " at t=" + fmtNum(simTime_) + " s, totalPts=" + std::to_string(totalPts_));
				refreshTelemetry();
			});
			clearBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { clearAll(); });
			toggleCfgBtn_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				cfgVisible_ = !cfgVisible_;
				cfgPanel_->Show(cfgVisible_);
				toggleCfgBtn_->SetLabel(cfgVisible_ ? "Hide Generator" : "Show Generator");
				Layout();
			});
			presetChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { applyPreset(presetChoice_->GetSelection()); });
			timerSpin_->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { restartTimer(); });
			timerSpin_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { restartTimer(); });
			dtIn_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
				const double v = parseDoubleSafe(dtIn_->GetValue(), dt_);
				if (v >= 0.00001 && v <= 60.0) {
					dt_ = v;
					refreshTelemetry();
				}
			});
			autoDtBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				const double mf = (std::max)(0.2, maxActiveFreq());
				dt_ = std::clamp(1.0 / (25.0 * mf), 0.00001, 1.0);
				ptsPerTick_ = std::clamp(static_cast<int>(std::round((timerMs_ / 1000.0) / dt_)), 1, 10000);
				dtIn_->ChangeValue(wxString::FromAscii(fmtNum(dt_).c_str()));
				batchSpin_->SetValue(ptsPerTick_);
				LIVETREND_LOG_VERBOSE("LiveTrend: Auto dt -> dt=" + fmtNum(dt_) + " s, ptsPerTick=" + std::to_string(ptsPerTick_) + ", maxFreq=" + fmtNum(mf) + " Hz");
				refreshTelemetry();
			});
			batchSpin_->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) { ptsPerTick_ = batchSpin_->GetValue(); });
			wallClockChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
				if (wallClockChk_->GetValue()) {
					tc_->Show();
					split_->SplitHorizontally(tc_, gvLive_, FromDIP(135));
				} else {
					split_->Unsplit(tc_);
				}
				Layout();
			});

			Bind(wxEVT_TIMER, &LiveTrendShowcasePanel::onTick, this, timer_.GetId());
			Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent& e) {
				if (e.GetEventObject() == this) {
					timer_.Stop();
				}
				e.Skip();
			});

			tc_->onDetach = [this]() {
				if (detachedWin_) { detachedWin_->Raise(); return; }
				LIVETREND_LOG_VERBOSE("LiveTrend: detaching wall-clock trend window");
				auto* f = new wxFrame(this, wxID_ANY, "Detached Trend - Graph View", wxDefaultPosition, wxSize(860, 540));
				auto* gvDet = new WxGraph::GraphViewPanel(f);
				const auto all = tc_->exportAll();
				for (size_t i = 0; i < all.size(); ++i) {
					const auto& ex = all[i];
					const wxColour col = i < channels_.size() ? channels_[i].color : accent_;
					auto* dc = gvDet->addSeries(ex.meta.device, ex.meta.name, ex.meta.unit, col);
					if (dc && !ex.pts.empty()) {
						const auto wallNow = std::chrono::system_clock::now();
						std::vector<WxGraph::DataCollector::TimedPoint> tps;
						tps.reserve(ex.pts.size());
						for (const auto& pt : ex.pts) tps.push_back({ pt.first, pt.second, wallNow });
						dc->addValues(tps);
					}
				}
				gvDet->seriesList()->entriesChanged();
				gvDet->refreshPlot();
				gvDet->fitAll();
				auto* fs = new wxBoxSizer(wxVERTICAL);
				fs->Add(gvDet, 1, wxEXPAND);
				f->SetSizer(fs);
				detachedWin_ = f;
				tc_->setDetached(true);
				f->Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& ev) {
					detachedWin_ = nullptr;
					tc_->setDetached(false);
					ev.Skip();
				});
				f->Show();
			};
			tc_->onDock = [this]() {
				if (detachedWin_) detachedWin_->Close();
				tc_->setDetached(false);
			};

			lastRateSampleMs_ = wxGetUTCTimeMillis();
			refreshTelemetry();
			timer_.Start(timerMs_);
		}

	private:
		struct RowWidgets {
			wxCheckBox* enabled = nullptr;
			wxStaticText* nameLbl = nullptr;
			wxChoice* wave = nullptr;
			wxTextCtrl* peak = nullptr;
			wxTextCtrl* offset = nullptr;
			wxTextCtrl* freq = nullptr;
			wxTextCtrl* duty = nullptr;
			wxTextCtrl* phase = nullptr;
			wxTextCtrl* aux = nullptr;
			wxTextCtrl* noise = nullptr;
			wxPanel* swatch = nullptr;
		};

		double maxActiveFreq() const {
			double mf = 0.0;
			for (const auto& c : channels_) {
				if (c.enabled && c.wave != WaveKind::DcNoise && c.freqHz > mf) mf = c.freqHz;
			}
			return mf;
		}

		void refreshTelemetry() {
			const double fs = dt_ > 1e-9 ? (1.0 / dt_) : 0.0;
			telemetry_->updateMetrics(paused_, measuredFps_, measuredPtsPerSec_, totalPts_, simTime_, fs, maxActiveFreq());
		}

		void initDefaults() {
			channels_ = {
				ChannelCfg{ true, "ch1/v", "Channel A", "Voltage", "V", false, accent_,
					WaveKind::Sine, 10.0, 0.0, 0.20, 50.0, 0.0, 0.35, 0.0 },
				ChannelCfg{ true, "ch1/h", "Channel A", "Harmonic", "V", false, wxColour(22, 163, 74),
					WaveKind::Cosine, 3.5, 0.0, 0.40, 50.0, 0.0, 0.35, 0.0 },
				ChannelCfg{ true, "ch2/i", "Channel B", "Current", "mA", true, wxColour(234, 122, 18),
					WaveKind::Sine, 40.0, 150.0, 0.10, 50.0, 0.0, 0.35, 0.0 },
				ChannelCfg{ false, "ch3/pwm", "Channel C", "Aux PWM", "V", false, wxColour(147, 51, 234),
					WaveKind::SquarePWM, 5.0, 2.5, 0.30, 35.0, 0.0, 0.35, 0.0 }
			};
		}

		void syncRowToConfig(size_t i, bool visChanged) {
			LIVETREND_TRACE_ARGS(i, visChanged);
			if (i >= channels_.size() || i >= rows_.size()) return;
			auto& c = channels_[i];
			const auto& rw = rows_[i];
			c.enabled = rw.enabled->GetValue();
			c.wave = static_cast<WaveKind>(rw.wave->GetSelection());
			c.peak = parseDoubleSafe(rw.peak->GetValue(), c.peak);
			c.offset = parseDoubleSafe(rw.offset->GetValue(), c.offset);
			c.freqHz = parseDoubleSafe(rw.freq->GetValue(), c.freqHz);
			c.dutyPct = std::clamp(parseDoubleSafe(rw.duty->GetValue(), c.dutyPct), 1.0, 99.0);
			c.phaseDeg = parseDoubleSafe(rw.phase->GetValue(), c.phaseDeg);
			c.auxParam = parseDoubleSafe(rw.aux->GetValue(), c.auxParam);
			c.noiseRms = (std::max)(0.0, parseDoubleSafe(rw.noise->GetValue(), c.noiseRms));
			if (visChanged && series_[i]) {
				series_[i]->setVisible(c.enabled);
				gvLive_->seriesList()->entriesChanged();
				gvLive_->refreshPlot();
			}
			refreshTelemetry();
		}

		void pushConfigToWidgets() {
			for (size_t i = 0; i < channels_.size() && i < rows_.size(); ++i) {
				const auto& c = channels_[i];
				auto& rw = rows_[i];
				rw.enabled->SetValue(c.enabled);
				rw.wave->SetSelection(static_cast<int>(c.wave));
				rw.peak->ChangeValue(wxString::FromAscii(fmtNum(c.peak).c_str()));
				rw.offset->ChangeValue(wxString::FromAscii(fmtNum(c.offset).c_str()));
				rw.freq->ChangeValue(wxString::FromAscii(fmtNum(c.freqHz).c_str()));
				rw.duty->ChangeValue(wxString::FromAscii(fmtNum(c.dutyPct).c_str()));
				rw.phase->ChangeValue(wxString::FromAscii(fmtNum(c.phaseDeg).c_str()));
				rw.aux->ChangeValue(wxString::FromAscii(fmtNum(c.auxParam).c_str()));
				rw.noise->ChangeValue(wxString::FromAscii(fmtNum(c.noiseRms).c_str()));
				if (series_[i]) series_[i]->setVisible(c.enabled);
			}
			gvLive_->seriesList()->entriesChanged();
			gvLive_->refreshPlot();
		}

		void applyPreset(int idx) {
			LIVETREND_TRACE_ARGS(idx);
			initDefaults();
			if (idx == 0) {
				timerMs_ = 100; dt_ = 0.05; ptsPerTick_ = 1;
			} else if (idx == 1) {
				// FFT Multi-Harmonic test
				timerMs_ = 50; dt_ = 0.01; ptsPerTick_ = 2;
				channels_[0].wave = WaveKind::TwoToneHarmonic; channels_[0].peak = 8.0; channels_[0].freqHz = 1.0; channels_[0].auxParam = 0.45; channels_[0].noiseRms = 0.25;
				channels_[1].wave = WaveKind::SineRipple;      channels_[1].peak = 4.0; channels_[1].freqHz = 2.0; channels_[1].auxParam = 0.30;
				channels_[2].wave = WaveKind::DampedSine;      channels_[2].peak = 50.0; channels_[2].offset = 100.0; channels_[2].freqHz = 1.5; channels_[2].auxParam = 0.6;
				channels_[3].enabled = false;
			} else if (idx == 2) {
				// PWM & Triangle
				timerMs_ = 50; dt_ = 0.02; ptsPerTick_ = 1;
				channels_[0].wave = WaveKind::Triangle;  channels_[0].peak = 10.0; channels_[0].freqHz = 0.5; channels_[0].dutyPct = 30.0;
				channels_[1].wave = WaveKind::Sawtooth;  channels_[1].peak = 5.0;  channels_[1].freqHz = 0.5; channels_[1].dutyPct = 70.0;
				channels_[2].enabled = false;
				channels_[3].enabled = true; channels_[3].wave = WaveKind::SquarePWM; channels_[3].peak = 5.0; channels_[3].offset = 2.5; channels_[3].freqHz = 1.0; channels_[3].dutyPct = 25.0;
			} else if (idx == 3) {
				// High-rate GUI stress test
				timerMs_ = 16; dt_ = 0.002; ptsPerTick_ = 20;
				channels_[0].wave = WaveKind::TwoToneHarmonic; channels_[0].freqHz = 3.0; channels_[0].noiseRms = 0.3;
				channels_[1].wave = WaveKind::SquarePWM;       channels_[1].freqHz = 2.0; channels_[1].dutyPct = 40.0;
				channels_[2].wave = WaveKind::Triangle;        channels_[2].freqHz = 1.5; channels_[2].dutyPct = 50.0;
				channels_[3].enabled = true; channels_[3].wave = WaveKind::Sawtooth; channels_[3].freqHz = 4.0;
			}
			LIVETREND_LOG_VERBOSE("LiveTrend: applied preset=" + std::to_string(idx)
				+ ", timerMs=" + std::to_string(timerMs_) + ", dt=" + fmtNum(dt_) + ", ptsPerTick=" + std::to_string(ptsPerTick_));
			timerSpin_->SetValue(timerMs_);
			dtIn_->ChangeValue(wxString::FromAscii(fmtNum(dt_).c_str()));
			batchSpin_->SetValue(ptsPerTick_);
			pushConfigToWidgets();
			clearAll();
			restartTimer();
		}

		void restartTimer() {
			timerMs_ = std::clamp(timerSpin_->GetValue(), 5, 5000);
			LIVETREND_TRACE_ARGS(timerMs_);
			timer_.Start(timerMs_);
		}

		void clearAll() {
			LIVETREND_TRACE();
			LIVETREND_LOG_VERBOSE("LiveTrend: clearing all data (prev simTime=" + fmtNum(simTime_) + " s, totalPts=" + std::to_string(totalPts_) + ")");
			simTime_ = 0.0;
			totalPts_ = 0;
			windowPts_ = 0;
			windowTicks_ = 0;
			lastRateSampleMs_ = wxGetUTCTimeMillis();
			lastVerboseTelemetryMs_ = lastRateSampleMs_;
			tc_->clear();
			for (size_t i = 0; i < series_.size(); ++i) {
				if (series_[i]) series_[i]->clearAllData();
			}
			gvLive_->seriesList()->updatePointCounts();
			gvLive_->refreshPlot();
			refreshTelemetry();
		}

		void onTick(wxTimerEvent&) {
			if (paused_ || inTick_) return;
			struct ResetFlag {
				bool& f;
				explicit ResetFlag(bool& flag) : f(flag) { f = true; }
				~ResetFlag() { f = false; }
			} guard(inTick_);

			const auto wallNow = std::chrono::system_clock::now();
			const size_t nCh = channels_.size();
			const bool feedStrip = !tc_->isDetached();
			std::array<std::vector<WxGraph::DataCollector::TimedPoint>, 4> chPts;
			std::array<std::vector<double>, 4> tcVals;
			for (size_t i = 0; i < nCh; ++i) {
				if (channels_[i].enabled) {
					if (series_[i]) chPts[i].reserve(static_cast<size_t>(ptsPerTick_));
					if (feedStrip) tcVals[i].reserve(static_cast<size_t>(ptsPerTick_));
				}
			}

			for (int k = 0; k < ptsPerTick_; ++k) {
				simTime_ += dt_;
				for (size_t i = 0; i < nCh; ++i) {
					const auto& c = channels_[i];
					if (!c.enabled) continue;
					const double val = evalWaveform(c, simTime_, rng_);
					if (series_[i]) chPts[i].push_back({ simTime_, val, wallNow });
					if (feedStrip) tcVals[i].push_back(val);
					++totalPts_;
					++windowPts_;
				}
			}

			for (size_t i = 0; i < nCh; ++i) {
				if (series_[i] && !chPts[i].empty()) series_[i]->addValues(chPts[i]);
			}

			if (feedStrip) {
				for (size_t i = 0; i < nCh; ++i) {
					if (tcVals[i].empty()) continue;
					const auto& c = channels_[i];
					const std::string grp = "ch" + std::to_string(i + 1);
					WxGraph::TrendChart::Sample meta{ c.id, c.device, c.name, c.name, c.unit, 0.0, true, c.rightAxis, grp };
					tc_->addSeriesValues(meta, tcVals[i]);
				}
			}
			gvLive_->seriesList()->updatePointCounts();
			gvLive_->refreshPlot();

			++windowTicks_;
			const wxLongLong nowMs = wxGetUTCTimeMillis();
			const wxLongLong elapsed = nowMs - lastRateSampleMs_;
			if (elapsed >= 500) {
				const double sec = static_cast<double>(elapsed.GetValue()) / 1000.0;
				measuredFps_ = static_cast<double>(windowTicks_) / sec;
				measuredPtsPerSec_ = static_cast<double>(windowPts_) / sec;
				windowTicks_ = 0;
				windowPts_ = 0;
				lastRateSampleMs_ = nowMs;
			}
			if (nowMs - lastVerboseTelemetryMs_ >= 5000) {
				lastVerboseTelemetryMs_ = nowMs;
				LIVETREND_LOG_VERBOSE("LiveTrend telemetry: t=" + fmtNum(simTime_) + " s, totalPts=" + std::to_string(totalPts_)
					+ ", uiHz=" + fmtNum(measuredFps_) + ", throughput=" + fmtNum(measuredPtsPerSec_) + " pts/s");
			}
			refreshTelemetry();
		}

		wxColour accent_;
		wxTimer timer_;
		std::mt19937 rng_;
		std::array<ChannelCfg, 4> channels_;
		std::array<WxGraph::DataCollector*, 4> series_{ { nullptr, nullptr, nullptr, nullptr } };
		std::vector<RowWidgets> rows_;

		wxButton* pauseBtn_ = nullptr;
		wxButton* toggleCfgBtn_ = nullptr;
		wxChoice* presetChoice_ = nullptr;
		wxSpinCtrl* timerSpin_ = nullptr;
		wxTextCtrl* dtIn_ = nullptr;
		wxSpinCtrl* batchSpin_ = nullptr;
		wxCheckBox* wallClockChk_ = nullptr;
		LiveTelemetryStrip* telemetry_ = nullptr;
		wxScrolledWindow* cfgPanel_ = nullptr;
		wxSplitterWindow* split_ = nullptr;
		WxGraph::TrendChart* tc_ = nullptr;
		WxGraph::GraphViewPanel* gvLive_ = nullptr;
		wxFrame* detachedWin_ = nullptr;

		bool paused_ = false;
		bool inTick_ = false;
		bool cfgVisible_ = true;
		int timerMs_ = 100;
		double dt_ = 0.05;
		int ptsPerTick_ = 1;
		double simTime_ = 0.0;
		uint64_t totalPts_ = 0;
		uint64_t windowPts_ = 0;
		uint64_t windowTicks_ = 0;
		wxLongLong lastRateSampleMs_ = 0;
		wxLongLong lastVerboseTelemetryMs_ = 0;
		double measuredFps_ = 0.0;
		double measuredPtsPerSec_ = 0.0;
	};

} // namespace ModuleShowcase::LiveTrendUI
