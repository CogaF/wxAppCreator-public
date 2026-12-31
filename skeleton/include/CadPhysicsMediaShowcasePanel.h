#pragma once

// Showcase panel for Graphics, 3D/CAD, Physics, Optimization, Scientific Data & Audio/Video:
//   SDL3, Dear ImGui, Blend2D, Skia, OpenGL/GLEW/FreeGLUT/GLFW,
//   Assimp, JoltPhysics, Ceres, NLopt, OpenCASCADE, CGAL, HDF5+HighFive, FFmpeg, miniaudio.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif

#if defined(APP_WITH_GLEW) && __has_include(<GL/glew.h>)
#include <GL/glew.h>
#define SHOWCASE_HAS_GLEW 1
#endif

#if defined(APP_WITH_FREEGLUT) && __has_include(<GL/freeglut.h>)
#include <GL/freeglut.h>
#define SHOWCASE_HAS_FREEGLUT 1
#endif

#if defined(APP_WITH_GLFW) && __has_include(<GLFW/glfw3.h>)
#include <GLFW/glfw3.h>
#define SHOWCASE_HAS_GLFW 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <wx/bitmap.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/image.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/settings.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/stdpaths.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <wx/utils.h>

#if wxUSE_GLCANVAS
#include <wx/glcanvas.h>
#define SHOWCASE_HAS_WXGL 1
#endif

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4100 4127 4146 4244 4245 4267 4458 4702 4706 4996)
#endif

#if defined(APP_WITH_OPENCV) && __has_include(<opencv2/imgproc.hpp>)
#include <opencv2/imgproc.hpp>
#define SHOWCASE_HAS_OPENCV_CAD 1
#endif

#if defined(APP_WITH_SDL3) && __has_include(<SDL3/SDL.h>)
#include <SDL3/SDL.h>
#define SHOWCASE_HAS_SDL3 1
#endif

#if defined(APP_WITH_IMGUI) && __has_include(<imgui.h>)
#include <imgui.h>
#define SHOWCASE_HAS_IMGUI 1
#endif

#if defined(APP_WITH_BLEND2D) && __has_include(<blend2d.h>)
#include <blend2d.h>
#define SHOWCASE_HAS_BLEND2D 1
#endif

#if defined(APP_WITH_SKIA) && __has_include(<core/SkCanvas.h>) && __has_include(<core/SkSurface.h>)
#include <core/SkCanvas.h>
#include <core/SkColor.h>
#include <core/SkPaint.h>
#include <core/SkPath.h>
#include <core/SkSurface.h>
#define SHOWCASE_HAS_SKIA 1
#endif

#if defined(APP_WITH_ASSIMP) && __has_include(<assimp/Importer.hpp>) && __has_include(<assimp/postprocess.h>) && __has_include(<assimp/scene.h>)
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/version.h>
#define SHOWCASE_HAS_ASSIMP 1
#endif

#if defined(APP_WITH_JOLT) && __has_include(<Jolt/Jolt.h>) && __has_include(<Jolt/RegisterTypes.h>)
#include <Jolt/Jolt.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>
#define SHOWCASE_HAS_JOLT 1
#endif

#if defined(APP_WITH_CERES) && __has_include(<ceres/ceres.h>) && __has_include(<Eigen/Dense>) && __has_include(<absl/log/absl_check.h>)
#ifndef CERES_STATIC_DEFINE
#define CERES_STATIC_DEFINE 1
#endif
#include <ceres/ceres.h>
#define SHOWCASE_HAS_CERES 1
#endif

#if defined(APP_WITH_NLOPT) && __has_include(<nlopt.hpp>)
#include <nlopt.hpp>
#define SHOWCASE_HAS_NLOPT 1
#endif

#if defined(APP_WITH_OPENCASCADE)
#include "OcctHelper.h"
#define SHOWCASE_HAS_OCCT 1
#endif

#if defined(APP_WITH_CGAL) && __has_include(<CGAL/Simple_cartesian.h>) && __has_include(<CGAL/convex_hull_2.h>) && __has_include(<boost/version.hpp>)
#ifndef CGAL_NO_GMP
#define CGAL_NO_GMP 1
#endif
#ifndef CGAL_NO_MPFR
#define CGAL_NO_MPFR 1
#endif
#ifndef CGAL_DISABLE_GMP
#define CGAL_DISABLE_GMP 1
#endif
#include <CGAL/Simple_cartesian.h>
#include <CGAL/convex_hull_2.h>
#define SHOWCASE_HAS_CGAL 1
#endif

#if defined(APP_WITH_HDF5) && __has_include(<highfive/H5File.hpp>) && __has_include(<hdf5.h>)
#include <highfive/H5File.hpp>
#define SHOWCASE_HAS_HDF5 1
#endif

#if defined(APP_WITH_FFMPEG) && __has_include(<libavcodec/avcodec.h>) && __has_include(<libavformat/avformat.h>)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}
#define SHOWCASE_HAS_FFMPEG 1
#endif

#if defined(APP_WITH_MINIAUDIO) && __has_include(<miniaudio.h>)
#if !defined(MINIAUDIO_IMPLEMENTATION) && !defined(CADMEDIA_NO_MINIAUDIO_IMPL)
#define MINIAUDIO_IMPLEMENTATION
#endif
#include <miniaudio.h>
#define SHOWCASE_HAS_MINIAUDIO 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::CadPhysicsMediaUI {

#ifdef SHOWCASE_HAS_CERES
	struct SimpleQuadraticCost {
		template <typename T>
		bool operator()(const T* const x, T* residual) const {
			residual[0] = T(10.0) - x[0];
			return true;
		}
	};
#endif

#ifdef SHOWCASE_HAS_NLOPT
	inline double nloptObjective(const std::vector<double>& x, std::vector<double>&, void*) {
		const double dx = x[0] - 3.0;
		const double dy = x[1] + 2.5;
		return dx * dx + dy * dy + 1.5;
	}
#endif

#ifdef SHOWCASE_HAS_JOLT
	namespace JoltGlue {
		namespace Layers {
			static constexpr JPH::ObjectLayer NON_MOVING = 0;
			static constexpr JPH::ObjectLayer MOVING = 1;
			static constexpr JPH::ObjectLayer NUM_LAYERS = 2;
		}
		namespace BroadPhaseLayers {
			static constexpr JPH::BroadPhaseLayer NON_MOVING(0);
			static constexpr JPH::BroadPhaseLayer MOVING(1);
			static constexpr JPH::uint NUM_LAYERS(2);
		}
		class BPLayerInterfaceImpl final : public JPH::BroadPhaseLayerInterface {
		public:
			BPLayerInterfaceImpl() {
				map_[Layers::NON_MOVING] = BroadPhaseLayers::NON_MOVING;
				map_[Layers::MOVING] = BroadPhaseLayers::MOVING;
			}
			JPH::uint GetNumBroadPhaseLayers() const override { return BroadPhaseLayers::NUM_LAYERS; }
			JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override { return map_[layer]; }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
			const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override {
				return layer == BroadPhaseLayers::NON_MOVING ? "NON_MOVING" : "MOVING";
			}
#endif
		private:
			JPH::BroadPhaseLayer map_[Layers::NUM_LAYERS];
		};
		class ObjVsBPLayerFilter final : public JPH::ObjectVsBroadPhaseLayerFilter {
		public:
			bool ShouldCollide(JPH::ObjectLayer l1, JPH::BroadPhaseLayer l2) const override {
				if (l1 == Layers::NON_MOVING) return l2 == BroadPhaseLayers::MOVING;
				return true;
			}
		};
		class ObjLayerPairFilter final : public JPH::ObjectLayerPairFilter {
		public:
			bool ShouldCollide(JPH::ObjectLayer l1, JPH::ObjectLayer l2) const override {
				if (l1 == Layers::NON_MOVING) return l2 == Layers::MOVING;
				return true;
			}
		};
		inline void ensureRegistered() {
			static bool initialized = false;
			if (initialized) return;
			JPH::RegisterDefaultAllocator();
			JPH::Factory::sInstance = new JPH::Factory();
			JPH::RegisterTypes();
			initialized = true;
		}
	}
#endif

	// =========================================================================
	// Lightweight 2D DXF Geometry + Multi-Engine Viewer Canvas
	// =========================================================================
	struct DxfSegment {
		double x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
		wxColour color;
	};

	struct DxfDocument {
		std::vector<DxfSegment> segments;
		double minX = 0.0, minY = 0.0, maxX = 1.0, maxY = 1.0;
		int entityCount = 0;
		wxString sourceLabel;

		void computeBounds() {
			if (segments.empty()) {
				minX = -10.0; minY = -10.0; maxX = 10.0; maxY = 10.0;
				return;
			}
			minX = maxX = segments[0].x1;
			minY = maxY = segments[0].y1;
			for (const auto& s : segments) {
				minX = (std::min)({ minX, s.x1, s.x2 });
				maxX = (std::max)({ maxX, s.x1, s.x2 });
				minY = (std::min)({ minY, s.y1, s.y2 });
				maxY = (std::max)({ maxY, s.y1, s.y2 });
			}
			if (maxX - minX < 1e-6) { minX -= 1.0; maxX += 1.0; }
			if (maxY - minY < 1e-6) { minY -= 1.0; maxY += 1.0; }
		}
	};

	inline wxColour dxfAciColor(int aci, const wxColour& fallback) {
		switch (aci) {
		case 1: return wxColour(239, 68, 68);
		case 2: return wxColour(234, 179, 8);
		case 3: return wxColour(34, 197, 94);
		case 4: return wxColour(34, 211, 238);
		case 5: return wxColour(59, 130, 246);
		case 6: return wxColour(217, 70, 239);
		case 7: return fallback;
		default: return fallback;
		}
	}

	inline DxfDocument makeSampleDxf(const wxColour& accent) {
		DxfDocument doc;
		doc.sourceLabel = "Sample CAD Bracket";
		const wxColour cyan(34, 211, 238);
		const wxColour amber(245, 158, 11);
		auto addRect = [&](double x, double y, double w, double h, const wxColour& c) {
			doc.segments.push_back({ x, y, x + w, y, c });
			doc.segments.push_back({ x + w, y, x + w, y + h, c });
			doc.segments.push_back({ x + w, y + h, x, y + h, c });
			doc.segments.push_back({ x, y + h, x, y, c });
		};
		auto addCircle = [&](double cx, double cy, double r, const wxColour& c) {
			constexpr int N = 48;
			constexpr double kTwoPi = 6.283185307179586;
			for (int i = 0; i < N; ++i) {
				const double a0 = kTwoPi * i / N, a1 = kTwoPi * (i + 1) / N;
				doc.segments.push_back({ cx + r * std::cos(a0), cy + r * std::sin(a0),
					cx + r * std::cos(a1), cy + r * std::sin(a1), c });
			}
		};
		addRect(0.0, 0.0, 120.0, 70.0, accent);
		addRect(12.0, 12.0, 96.0, 46.0, cyan);
		addCircle(26.0, 35.0, 9.0, amber);
		addCircle(94.0, 35.0, 9.0, amber);
		addCircle(60.0, 35.0, 16.0, cyan);
		doc.segments.push_back({ 40.0, 35.0, 80.0, 35.0, amber });
		doc.segments.push_back({ 60.0, 15.0, 60.0, 55.0, amber });
		doc.entityCount = 7;
		doc.computeBounds();
		return doc;
	}

	inline DxfDocument parseDxfFile(const std::string& path, const wxColour& fallback) {
		DxfDocument doc;
		doc.sourceLabel = wxString::FromUTF8(std::filesystem::path(path).filename().string());
		std::ifstream in(path);
		if (!in) return doc;

		auto trim = [](std::string s) {
			while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
			size_t p = 0;
			while (p < s.size() && (s[p] == ' ' || s[p] == '\t')) ++p;
			return s.substr(p);
		};
		auto toD = [](const std::string& s, double def = 0.0) {
			try { return std::stod(s); } catch (...) { return def; }
		};
		auto toI = [](const std::string& s, int def = 0) {
			try { return std::stoi(s); } catch (...) { return def; }
		};

		std::string codeLine, valLine;
		bool inEntities = false;
		std::string curType;
		double x1 = 0, y1 = 0, x2 = 0, y2 = 0, cx = 0, cy = 0, rad = 0, aStart = 0, aEnd = 360;
		int aci = 7, polyFlags = 0;
		std::vector<std::pair<double, double>> polyPts;
		double vx = 0, vy = 0;
		bool hasVx = false, hasVy = false;

		auto flushEntity = [&]() {
			if (curType.empty()) return;
			const wxColour col = dxfAciColor(aci, fallback);
			if (curType == "LINE") {
				doc.segments.push_back({ x1, y1, x2, y2, col });
				++doc.entityCount;
			} else if (curType == "CIRCLE") {
				constexpr int N = 48;
				constexpr double kTwoPi = 6.283185307179586;
				for (int i = 0; i < N; ++i) {
					const double a0 = kTwoPi * i / N, a1 = kTwoPi * (i + 1) / N;
					doc.segments.push_back({ cx + rad * std::cos(a0), cy + rad * std::sin(a0),
						cx + rad * std::cos(a1), cy + rad * std::sin(a1), col });
				}
				++doc.entityCount;
			} else if (curType == "ARC") {
				double sDeg = aStart, eDeg = aEnd;
				while (eDeg <= sDeg) eDeg += 360.0;
				const int N = (std::max)(8, static_cast<int>((eDeg - sDeg) / 7.5));
				constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
				for (int i = 0; i < N; ++i) {
					const double t0 = (sDeg + (eDeg - sDeg) * i / N) * kDegToRad;
					const double t1 = (sDeg + (eDeg - sDeg) * (i + 1) / N) * kDegToRad;
					doc.segments.push_back({ cx + rad * std::cos(t0), cy + rad * std::sin(t0),
						cx + rad * std::cos(t1), cy + rad * std::sin(t1), col });
				}
				++doc.entityCount;
			} else if (curType == "LWPOLYLINE") {
				if (hasVx && hasVy) polyPts.emplace_back(vx, vy);
				for (size_t i = 1; i < polyPts.size(); ++i) {
					doc.segments.push_back({ polyPts[i - 1].first, polyPts[i - 1].second,
						polyPts[i].first, polyPts[i].second, col });
				}
				if ((polyFlags & 1) && polyPts.size() >= 3) {
					doc.segments.push_back({ polyPts.back().first, polyPts.back().second,
						polyPts.front().first, polyPts.front().second, col });
				}
				if (!polyPts.empty()) ++doc.entityCount;
			}
			curType.clear();
			x1 = y1 = x2 = y2 = cx = cy = rad = aStart = 0.0;
			aEnd = 360.0;
			aci = 7; polyFlags = 0;
			polyPts.clear();
			hasVx = hasVy = false;
		};

		while (std::getline(in, codeLine) && std::getline(in, valLine)) {
			const int code = toI(trim(codeLine), -1);
			const std::string val = trim(valLine);
			if (code == 2 && val == "ENTITIES") { inEntities = true; continue; }
			if (inEntities && code == 0 && val == "ENDSEC") { flushEntity(); break; }
			if (!inEntities) continue;
			if (code == 0) {
				flushEntity();
				curType = val;
				continue;
			}
			if (curType.empty()) continue;
			if (code == 62) { aci = toI(val, 7); continue; }
			if (curType == "LINE") {
				if (code == 10) x1 = toD(val);
				else if (code == 20) y1 = toD(val);
				else if (code == 11) x2 = toD(val);
				else if (code == 21) y2 = toD(val);
			} else if (curType == "CIRCLE" || curType == "ARC") {
				if (code == 10) cx = toD(val);
				else if (code == 20) cy = toD(val);
				else if (code == 40) rad = toD(val);
				else if (code == 50) aStart = toD(val);
				else if (code == 51) aEnd = toD(val);
			} else if (curType == "LWPOLYLINE") {
				if (code == 70) polyFlags = toI(val);
				else if (code == 10) {
					if (hasVx && hasVy) { polyPts.emplace_back(vx, vy); hasVy = false; }
					vx = toD(val); hasVx = true;
				} else if (code == 20) {
					vy = toD(val); hasVy = true;
				}
			}
		}
		flushEntity();
		doc.computeBounds();
		return doc;
	}

	class Cad2DCanvas final : public wxPanel {
	public:
		enum class Engine { Native = 0, Skia, OpenCV, Blend2D };

		Cad2DCanvas(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
			, accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(320, 260));
			doc_ = makeSampleDxf(accent_);

			Bind(wxEVT_PAINT, &Cad2DCanvas::onPaint, this);
			Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) { dragging_ = true; lastMouse_ = e.GetPosition(); CaptureMouse(); });
			Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if (dragging_) { dragging_ = false; if (HasCapture()) ReleaseMouse(); } });
			Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
				if (!dragging_ || !e.Dragging()) return;
				const wxPoint p = e.GetPosition();
				panX_ += p.x - lastMouse_.x;
				panY_ += p.y - lastMouse_.y;
				lastMouse_ = p;
				Refresh(false);
			});
			Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
				const double factor = (e.GetWheelRotation() > 0) ? 1.15 : (1.0 / 1.15);
				zoom_ = (std::max)(0.05, (std::min)(50.0, zoom_ * factor));
				Refresh(false);
			});
			Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) { resetView(); });
		}

		void setDocument(DxfDocument doc) {
			doc_ = std::move(doc);
			resetView();
		}

		void setEngine(Engine e) {
			engine_ = e;
			Refresh(false);
		}

		void resetView() {
			zoom_ = 1.0;
			panX_ = 0.0;
			panY_ = 0.0;
			Refresh(false);
		}

		const DxfDocument& document() const { return doc_; }

	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxSize sz = GetClientSize();
			if (sz.x <= 4 || sz.y <= 4) return;
			const bool dark = wxSystemSettings::GetAppearance().IsDark();
			const wxColour bg = dark ? wxColour(18, 22, 28) : wxColour(248, 250, 252);
			const wxColour gridCol = dark ? wxColour(42, 49, 60) : wxColour(216, 222, 232);
			const wxColour ink = dark ? wxColour(225, 232, 240) : wxColour(28, 35, 48);

			const double bw = (std::max)(1e-6, doc_.maxX - doc_.minX);
			const double bh = (std::max)(1e-6, doc_.maxY - doc_.minY);
			const double pad = 28.0;
			const double baseScale = (std::min)((sz.x - 2 * pad) / bw, (sz.y - 2 * pad) / bh);
			const double s = baseScale * zoom_;
			const double cxWorld = 0.5 * (doc_.minX + doc_.maxX);
			const double cyWorld = 0.5 * (doc_.minY + doc_.maxY);
			const double cxScr = sz.x * 0.5 + panX_;
			const double cyScr = sz.y * 0.5 + panY_;
			auto toScr = [&](double wx, double wy) -> std::pair<double, double> {
				return { cxScr + (wx - cxWorld) * s, cyScr - (wy - cyWorld) * s };
			};

			wxString engineName = "wxWidgets Native";
#ifdef SHOWCASE_HAS_SKIA
			if (engine_ == Engine::Skia) {
				engineName = "Skia";
				auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(sz.x, sz.y));
				if (surf) {
					SkCanvas* cv = surf->getCanvas();
					cv->clear(SkColorSetARGB(255, bg.Red(), bg.Green(), bg.Blue()));
					SkPaint gp;
					gp.setColor(SkColorSetARGB(255, gridCol.Red(), gridCol.Green(), gridCol.Blue()));
					gp.setStrokeWidth(1.0f);
					for (int x = 32; x < sz.x; x += 40) cv->drawLine(static_cast<float>(x), 0.0f, static_cast<float>(x), static_cast<float>(sz.y), gp);
					for (int y = 32; y < sz.y; y += 40) cv->drawLine(0.0f, static_cast<float>(y), static_cast<float>(sz.x), static_cast<float>(y), gp);

					SkPaint lp;
					lp.setAntiAlias(true);
					lp.setStrokeWidth(1.75f);
					for (const auto& seg : doc_.segments) {
						auto [x1, y1] = toScr(seg.x1, seg.y1);
						auto [x2, y2] = toScr(seg.x2, seg.y2);
						lp.setColor(SkColorSetARGB(255, seg.color.Red(), seg.color.Green(), seg.color.Blue()));
						cv->drawLine(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2), static_cast<float>(y2), lp);
					}
					SkPixmap pm;
					if (surf->peekPixels(&pm)) {
						wxImage wxImg(sz.x, sz.y);
						unsigned char* dst = wxImg.GetData();
						for (int y = 0; y < sz.y; ++y) {
							const uint8_t* row = static_cast<const uint8_t*>(pm.addr(0, y));
							for (int x = 0; x < sz.x; ++x) {
								dst[(y * sz.x + x) * 3 + 0] = row[x * 4 + 2];
								dst[(y * sz.x + x) * 3 + 1] = row[x * 4 + 1];
								dst[(y * sz.x + x) * 3 + 2] = row[x * 4 + 0];
							}
						}
						dc.DrawBitmap(wxBitmap(wxImg), 0, 0, false);
						drawHud(dc, sz, ink, engineName);
						return;
					}
				}
			}
#endif
#ifdef SHOWCASE_HAS_OPENCV_CAD
			if (engine_ == Engine::OpenCV) {
				engineName = "OpenCV";
				cv::Mat img(sz.y, sz.x, CV_8UC3, cv::Scalar(bg.Blue(), bg.Green(), bg.Red()));
				const cv::Scalar cvGrid(gridCol.Blue(), gridCol.Green(), gridCol.Red());
				for (int x = 32; x < sz.x; x += 40) cv::line(img, { x, 0 }, { x, sz.y }, cvGrid, 1);
				for (int y = 32; y < sz.y; y += 40) cv::line(img, { 0, y }, { sz.x, y }, cvGrid, 1);
				for (const auto& seg : doc_.segments) {
					auto [x1, y1] = toScr(seg.x1, seg.y1);
					auto [x2, y2] = toScr(seg.x2, seg.y2);
					cv::line(img,
						{ static_cast<int>(std::lround(x1)), static_cast<int>(std::lround(y1)) },
						{ static_cast<int>(std::lround(x2)), static_cast<int>(std::lround(y2)) },
						cv::Scalar(seg.color.Blue(), seg.color.Green(), seg.color.Red()), 2, cv::LINE_AA);
				}
				cv::Mat rgb;
				cv::cvtColor(img, rgb, cv::COLOR_BGR2RGB);
				if (!rgb.isContinuous()) rgb = rgb.clone();
				wxImage wxImg(rgb.cols, rgb.rows, rgb.data, true);
				dc.DrawBitmap(wxBitmap(wxImg), 0, 0, false);
				drawHud(dc, sz, ink, engineName);
				return;
			}
#endif
#ifdef SHOWCASE_HAS_BLEND2D
			if (engine_ == Engine::Blend2D) {
				engineName = "Blend2D";
				BLImage img(sz.x, sz.y, BL_FORMAT_PRGB32);
				BLContext bctx(img);
				bctx.setCompOp(BL_COMP_OP_SRC_COPY);
				bctx.fillAll(BLRgba32(bg.Red(), bg.Green(), bg.Blue(), 255));
				bctx.setCompOp(BL_COMP_OP_SRC_OVER);
				bctx.setStrokeWidth(1.0);
				bctx.setStrokeStyle(BLRgba32(gridCol.Red(), gridCol.Green(), gridCol.Blue(), 255));
				for (int x = 32; x < sz.x; x += 40) bctx.strokeLine(x, 0, x, sz.y);
				for (int y = 32; y < sz.y; y += 40) bctx.strokeLine(0, y, sz.x, y);
				bctx.setStrokeWidth(1.75);
				for (const auto& seg : doc_.segments) {
					auto [x1, y1] = toScr(seg.x1, seg.y1);
					auto [x2, y2] = toScr(seg.x2, seg.y2);
					bctx.setStrokeStyle(BLRgba32(seg.color.Red(), seg.color.Green(), seg.color.Blue(), 255));
					bctx.strokeLine(x1, y1, x2, y2);
				}
				bctx.end();
				BLImageData data{};
				img.getData(&data);
				wxImage wxImg(sz.x, sz.y);
				unsigned char* dst = wxImg.GetData();
				for (int y = 0; y < sz.y; ++y) {
					const uint8_t* row = static_cast<const uint8_t*>(data.pixelData) + y * data.stride;
					for (int x = 0; x < sz.x; ++x) {
						dst[(y * sz.x + x) * 3 + 0] = row[x * 4 + 2];
						dst[(y * sz.x + x) * 3 + 1] = row[x * 4 + 1];
						dst[(y * sz.x + x) * 3 + 2] = row[x * 4 + 0];
					}
				}
				dc.DrawBitmap(wxBitmap(wxImg), 0, 0, false);
				drawHud(dc, sz, ink, engineName);
				return;
			}
#endif
			dc.SetBackground(wxBrush(bg));
			dc.Clear();
			dc.SetPen(wxPen(gridCol, 1));
			for (int x = 32; x < sz.x; x += 40) dc.DrawLine(x, 0, x, sz.y);
			for (int y = 32; y < sz.y; y += 40) dc.DrawLine(0, y, sz.x, y);
			for (const auto& seg : doc_.segments) {
				auto [x1, y1] = toScr(seg.x1, seg.y1);
				auto [x2, y2] = toScr(seg.x2, seg.y2);
				dc.SetPen(wxPen(seg.color, 2));
				dc.DrawLine(static_cast<int>(std::lround(x1)), static_cast<int>(std::lround(y1)),
					static_cast<int>(std::lround(x2)), static_cast<int>(std::lround(y2)));
			}
			drawHud(dc, sz, ink, engineName);
		}

		void drawHud(wxDC& dc, const wxSize& sz, const wxColour& ink, const wxString& engineName) const {
			dc.SetTextForeground(ink);
			dc.DrawText(wxString::Format("2D DXF: %s | Entities: %d | Segments: %zu | Engine: %s | Zoom: %.0f%%",
				doc_.sourceLabel, doc_.entityCount, doc_.segments.size(), engineName, zoom_ * 100.0), 10, 8);
			dc.DrawText("Drag: Pan | Wheel: Zoom | Double-Click: Reset", 10, sz.y - 22);
		}

		wxColour accent_;
		DxfDocument doc_;
		Engine engine_ = Engine::Native;
		double zoom_ = 1.0;
		double panX_ = 0.0;
		double panY_ = 0.0;
		bool dragging_ = false;
		wxPoint lastMouse_;
	};

	// =========================================================================
	// 3D STEP / Mesh Viewer (wxWidgets Native, OpenCV, OpenGL wxGLCanvas)
	// =========================================================================
	struct CadMesh3D {
		struct Vec3 { double x, y, z; };
		struct Tri { unsigned int a, b, c; };
		std::vector<Vec3> verts;
		std::vector<Tri> tris;
		wxString sourceLabel;

		void normalizeUnit() {
			if (verts.empty()) return;
			Vec3 lo = verts[0], hi = verts[0];
			for (const auto& v : verts) {
				lo.x = (std::min)(lo.x, v.x); lo.y = (std::min)(lo.y, v.y); lo.z = (std::min)(lo.z, v.z);
				hi.x = (std::max)(hi.x, v.x); hi.y = (std::max)(hi.y, v.y); hi.z = (std::max)(hi.z, v.z);
			}
			const Vec3 ctr{ 0.5 * (lo.x + hi.x), 0.5 * (lo.y + hi.y), 0.5 * (lo.z + hi.z) };
			const double span = (std::max)({ hi.x - lo.x, hi.y - lo.y, hi.z - lo.z, 1e-6 });
			const double sc = 1.8 / span;
			for (auto& v : verts) {
				v.x = (v.x - ctr.x) * sc;
				v.y = (v.y - ctr.y) * sc;
				v.z = (v.z - ctr.z) * sc;
			}
		}
	};

	inline CadMesh3D makeSampleCadMesh() {
		CadMesh3D m;
		m.sourceLabel = "Sample Stepped CAD Block";
		auto addBox = [&](double x0, double y0, double z0, double x1, double y1, double z1) {
			const unsigned int b = static_cast<unsigned int>(m.verts.size());
			m.verts.push_back({ x0, y0, z0 }); m.verts.push_back({ x1, y0, z0 });
			m.verts.push_back({ x1, y1, z0 }); m.verts.push_back({ x0, y1, z0 });
			m.verts.push_back({ x0, y0, z1 }); m.verts.push_back({ x1, y0, z1 });
			m.verts.push_back({ x1, y1, z1 }); m.verts.push_back({ x0, y1, z1 });
			const unsigned int idx[12][3] = {
				{0,2,1},{0,3,2}, {4,5,6},{4,6,7},
				{0,1,5},{0,5,4}, {2,3,7},{2,7,6},
				{1,2,6},{1,6,5}, {3,0,4},{3,4,7}
			};
			for (const auto& t : idx) m.tris.push_back({ b + t[0], b + t[1], b + t[2] });
		};
		addBox(-0.9, -0.6, -0.5, 0.9, 0.6, -0.1);
		addBox(-0.9, -0.6, -0.1, -0.2, 0.6, 0.7);
		addBox(0.2, -0.35, -0.1, 0.7, 0.35, 0.3);
		m.normalizeUnit();
		return m;
	}

#ifdef SHOWCASE_HAS_WXGL
	class Cad3DGlCanvas final : public wxGLCanvas {
	public:
		Cad3DGlCanvas(wxWindow* parent, wxColour accent)
			: wxGLCanvas(parent, wxID_ANY, nullptr, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
			, accent_(accent) {
			ctx_ = new wxGLContext(this);
			SetMinSize(wxSize(320, 260));
			Bind(wxEVT_PAINT, &Cad3DGlCanvas::onPaint, this);
			Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) { dragging_ = true; lastMouse_ = e.GetPosition(); CaptureMouse(); });
			Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if (dragging_) { dragging_ = false; if (HasCapture()) ReleaseMouse(); } });
			Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
				if (!dragging_ || !e.Dragging()) return;
				const wxPoint p = e.GetPosition();
				yawDeg_ += (p.x - lastMouse_.x) * 0.6;
				pitchDeg_ = (std::max)(-85.0, (std::min)(85.0, pitchDeg_ + (p.y - lastMouse_.y) * 0.6));
				lastMouse_ = p;
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
			Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
				const double factor = (e.GetWheelRotation() > 0) ? 1.12 : (1.0 / 1.12);
				zoom_ = (std::max)(0.2, (std::min)(12.0, zoom_ * factor));
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
			Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) {
				yawDeg_ = 38.0; pitchDeg_ = 26.0; zoom_ = 1.0;
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
		}
		~Cad3DGlCanvas() override { delete ctx_; }

		void setMesh(const CadMesh3D* m) { mesh_ = m; Refresh(false); }
		void setWireframe(bool wf) { wireframe_ = wf; Refresh(false); }
		void setCamera(double yaw, double pitch, double zoom) {
			yawDeg_ = yaw; pitchDeg_ = pitch; zoom_ = zoom;
			Refresh(false);
		}
		double yaw() const { return yawDeg_; }
		double pitch() const { return pitchDeg_; }
		double zoom() const { return zoom_; }
		std::function<void(double, double, double)> onCameraChanged;

	private:
		void onPaint(wxPaintEvent&) {
			wxPaintDC dc(this);
			if (!IsShownOnScreen()) return;
			SetCurrent(*ctx_);
#ifdef SHOWCASE_HAS_GLEW
			if (!glewInited_) {
				glewExperimental = GL_TRUE;
				glewInit();
				glewInited_ = true;
			}
#endif
			const wxSize sz = GetClientSize();
			const int w = (std::max)(1, sz.x);
			const int h = (std::max)(1, sz.y);
			glViewport(0, 0, w, h);

			const bool dark = wxSystemSettings::GetAppearance().IsDark();
			if (dark) glClearColor(0.07f, 0.086f, 0.11f, 1.0f);
			else glClearColor(0.96f, 0.97f, 0.99f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			glEnable(GL_DEPTH_TEST);

			glMatrixMode(GL_PROJECTION);
			glLoadIdentity();
			const double aspect = static_cast<double>(w) / static_cast<double>(h);
			const double halfH = 1.35 / zoom_;
			const double halfW = halfH * aspect;
			glOrtho(-halfW, halfW, -halfH, halfH, -10.0, 10.0);

			glMatrixMode(GL_MODELVIEW);
			glLoadIdentity();
			glRotated(pitchDeg_, 1.0, 0.0, 0.0);
			glRotated(yawDeg_, 0.0, 1.0, 0.0);

			// Axes
			glLineWidth(2.0f);
			glBegin(GL_LINES);
			glColor3f(0.95f, 0.35f, 0.35f); glVertex3d(0, 0, 0); glVertex3d(1.2, 0, 0);
			glColor3f(0.35f, 0.85f, 0.45f); glVertex3d(0, 0, 0); glVertex3d(0, 1.2, 0);
			glColor3f(0.35f, 0.65f, 0.95f); glVertex3d(0, 0, 0); glVertex3d(0, 0, 1.2);
			glEnd();

			if (mesh_ && !mesh_->tris.empty()) {
				glPolygonMode(GL_FRONT_AND_BACK, wireframe_ ? GL_LINE : GL_FILL);
				glBegin(GL_TRIANGLES);
				const float ar = accent_.Red() / 255.0f;
				const float ag = accent_.Green() / 255.0f;
				const float ab = accent_.Blue() / 255.0f;
				for (const auto& t : mesh_->tris) {
					const auto& a = mesh_->verts[t.a];
					const auto& b = mesh_->verts[t.b];
					const auto& c = mesh_->verts[t.c];
					const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
					const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
					double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
					const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
					if (nl > 1e-9) { nx /= nl; ny /= nl; nz /= nl; }
					const double lum = 0.35 + 0.65 * std::abs(nx * 0.4 + ny * 0.75 + nz * 0.52);
					glColor3f(static_cast<float>(ar * lum), static_cast<float>(ag * lum), static_cast<float>(ab * lum));
					glVertex3d(a.x, a.y, a.z);
					glVertex3d(b.x, b.y, b.z);
					glVertex3d(c.x, c.y, c.z);
				}
				glEnd();
				glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
			}
			SwapBuffers();
		}

		wxGLContext* ctx_ = nullptr;
		wxColour accent_;
		const CadMesh3D* mesh_ = nullptr;
		bool wireframe_ = false;
		bool glewInited_ = false;
		double yawDeg_ = 38.0;
		double pitchDeg_ = 26.0;
		double zoom_ = 1.0;
		bool dragging_ = false;
		wxPoint lastMouse_;
	};
#endif

	class Cad3DSoftCanvas final : public wxPanel {
	public:
		enum class Engine { Native = 0, OpenCV };

		Cad3DSoftCanvas(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
			, accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(320, 260));
			Bind(wxEVT_PAINT, &Cad3DSoftCanvas::onPaint, this);
			Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) { dragging_ = true; lastMouse_ = e.GetPosition(); CaptureMouse(); });
			Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { if (dragging_) { dragging_ = false; if (HasCapture()) ReleaseMouse(); } });
			Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
				if (!dragging_ || !e.Dragging()) return;
				const wxPoint p = e.GetPosition();
				yawDeg_ += (p.x - lastMouse_.x) * 0.6;
				pitchDeg_ = (std::max)(-85.0, (std::min)(85.0, pitchDeg_ + (p.y - lastMouse_.y) * 0.6));
				lastMouse_ = p;
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
			Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
				const double factor = (e.GetWheelRotation() > 0) ? 1.12 : (1.0 / 1.12);
				zoom_ = (std::max)(0.2, (std::min)(12.0, zoom_ * factor));
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
			Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent&) {
				yawDeg_ = 38.0; pitchDeg_ = 26.0; zoom_ = 1.0;
				if (onCameraChanged) onCameraChanged(yawDeg_, pitchDeg_, zoom_);
				Refresh(false);
			});
		}

		void setMesh(const CadMesh3D* m) { mesh_ = m; Refresh(false); }
		void setEngine(Engine e) { engine_ = e; Refresh(false); }
		void setWireframe(bool wf) { wireframe_ = wf; Refresh(false); }
		void setCamera(double yaw, double pitch, double zoom) {
			yawDeg_ = yaw; pitchDeg_ = pitch; zoom_ = zoom;
			Refresh(false);
		}
		double yaw() const { return yawDeg_; }
		double pitch() const { return pitchDeg_; }
		double zoom() const { return zoom_; }
		std::function<void(double, double, double)> onCameraChanged;

	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxSize sz = GetClientSize();
			if (sz.x <= 4 || sz.y <= 4) return;
			const bool dark = wxSystemSettings::GetAppearance().IsDark();
			const wxColour bg = dark ? wxColour(18, 22, 28) : wxColour(248, 250, 252);
			const wxColour ink = dark ? wxColour(225, 232, 240) : wxColour(28, 35, 48);
			const wxColour edgeCol = dark ? wxColour(22, 26, 34) : wxColour(48, 56, 68);

			constexpr double kDeg = 3.14159265358979323846 / 180.0;
			const double cy = std::cos(yawDeg_ * kDeg), sy = std::sin(yawDeg_ * kDeg);
			const double cp = std::cos(pitchDeg_ * kDeg), sp = std::sin(pitchDeg_ * kDeg);
			const double sc = (std::min)(sz.x, sz.y) * 0.34 * zoom_;
			auto proj = [&](const CadMesh3D::Vec3& v) -> std::array<double, 3> {
				const double x1 = v.x * cy + v.z * sy;
				const double z1 = -v.x * sy + v.z * cy;
				const double y2 = v.y * cp - z1 * sp;
				const double z2 = v.y * sp + z1 * cp;
				return { sz.x * 0.5 + x1 * sc, sz.y * 0.5 - y2 * sc, z2 };
			};

			struct DrawTri { wxPoint pts[3]; double depth; wxColour fill; };
			std::vector<DrawTri> drawList;
			if (mesh_) {
				drawList.reserve(mesh_->tris.size());
				for (const auto& t : mesh_->tris) {
					const auto& va = mesh_->verts[t.a];
					const auto& vb = mesh_->verts[t.b];
					const auto& vc = mesh_->verts[t.c];
					const auto pa = proj(va), pb = proj(vb), pc = proj(vc);
					const double ux = vb.x - va.x, uy = vb.y - va.y, uz = vb.z - va.z;
					const double vx = vc.x - va.x, vy = vc.y - va.y, vz = vc.z - va.z;
					double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
					const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
					if (nl > 1e-9) { nx /= nl; ny /= nl; nz /= nl; }
					const double lum = 0.35 + 0.65 * std::abs(nx * 0.4 + ny * 0.75 + nz * 0.52);
					const wxColour col(
						static_cast<unsigned char>((std::min)(255.0, accent_.Red() * lum)),
						static_cast<unsigned char>((std::min)(255.0, accent_.Green() * lum)),
						static_cast<unsigned char>((std::min)(255.0, accent_.Blue() * lum)));
					drawList.push_back({
						{ wxPoint(static_cast<int>(std::lround(pa[0])), static_cast<int>(std::lround(pa[1]))),
						  wxPoint(static_cast<int>(std::lround(pb[0])), static_cast<int>(std::lround(pb[1]))),
						  wxPoint(static_cast<int>(std::lround(pc[0])), static_cast<int>(std::lround(pc[1]))) },
						(pa[2] + pb[2] + pc[2]) / 3.0,
						col
					});
				}
				std::sort(drawList.begin(), drawList.end(), [](const DrawTri& a, const DrawTri& b) { return a.depth < b.depth; });
			}

			wxString engineName = "wxWidgets Native";
#ifdef SHOWCASE_HAS_OPENCV_CAD
			if (engine_ == Engine::OpenCV) {
				engineName = "OpenCV";
				cv::Mat img(sz.y, sz.x, CV_8UC3, cv::Scalar(bg.Blue(), bg.Green(), bg.Red()));
				const cv::Scalar cvEdge(edgeCol.Blue(), edgeCol.Green(), edgeCol.Red());
				for (const auto& dt : drawList) {
					std::vector<cv::Point> poly = {
						{ dt.pts[0].x, dt.pts[0].y }, { dt.pts[1].x, dt.pts[1].y }, { dt.pts[2].x, dt.pts[2].y }
					};
					if (!wireframe_) {
						cv::fillConvexPoly(img, poly, cv::Scalar(dt.fill.Blue(), dt.fill.Green(), dt.fill.Red()), cv::LINE_AA);
					}
					cv::polylines(img, poly, true, wireframe_ ? cv::Scalar(dt.fill.Blue(), dt.fill.Green(), dt.fill.Red()) : cvEdge, 1, cv::LINE_AA);
				}
				cv::Mat rgb;
				cv::cvtColor(img, rgb, cv::COLOR_BGR2RGB);
				if (!rgb.isContinuous()) rgb = rgb.clone();
				wxImage wxImg(rgb.cols, rgb.rows, rgb.data, true);
				dc.DrawBitmap(wxBitmap(wxImg), 0, 0, false);
				drawHud(dc, sz, ink, engineName);
				return;
			}
#endif
			dc.SetBackground(wxBrush(bg));
			dc.Clear();
			for (const auto& dt : drawList) {
				dc.SetPen(wxPen(wireframe_ ? dt.fill : edgeCol, 1));
				dc.SetBrush(wireframe_ ? *wxTRANSPARENT_BRUSH : wxBrush(dt.fill));
				dc.DrawPolygon(3, dt.pts);
			}
			drawHud(dc, sz, ink, engineName);
		}

		void drawHud(wxDC& dc, const wxSize& sz, const wxColour& ink, const wxString& engineName) const {
			dc.SetTextForeground(ink);
			dc.DrawText(wxString::Format("3D CAD: %s | Verts: %zu | Tris: %zu | Engine: %s | Yaw: %.0f Pitch: %.0f Zoom: %.0f%%",
				mesh_ ? mesh_->sourceLabel : wxString("(none)"),
				mesh_ ? mesh_->verts.size() : 0, mesh_ ? mesh_->tris.size() : 0,
				engineName, yawDeg_, pitchDeg_, zoom_ * 100.0), 10, 8);
			dc.DrawText("Drag: Rotate | Wheel: Zoom | Double-Click: Reset", 10, sz.y - 22);
		}

		wxColour accent_;
		const CadMesh3D* mesh_ = nullptr;
		Engine engine_ = Engine::Native;
		bool wireframe_ = false;
		double yawDeg_ = 38.0;
		double pitchDeg_ = 26.0;
		double zoom_ = 1.0;
		bool dragging_ = false;
		wxPoint lastMouse_;
	};

	// =========================================================================
	// Autonomous Child-Process OpenGL Mirror (GLFW / FreeGLUT + Shared Memory)
	// =========================================================================
	struct GlMirrorShared {
		uint32_t magic;
		uint32_t version;
		std::atomic<uint64_t> seq;
		double yawDeg;
		double pitchDeg;
		double zoom;
		int32_t wireframe;
		int32_t closeRequested;
		int32_t lastWriter; // 1 = wxWidgets parent, 2 = GL child
	};

	class GlMirrorMapping {
	public:
		~GlMirrorMapping() { close(); }

		bool create(const std::string& name) {
			close();
#ifdef _WIN32
			handle_ = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
				static_cast<DWORD>(sizeof(GlMirrorShared)), name.c_str());
			if (!handle_) return false;
			ptr_ = static_cast<GlMirrorShared*>(MapViewOfFile(handle_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(GlMirrorShared)));
			if (!ptr_) { CloseHandle(handle_); handle_ = nullptr; return false; }
#else
			(void)name;
			return false;
#endif
			std::memset(ptr_, 0, sizeof(GlMirrorShared));
			ptr_->magic = 0x57584D4Cu;
			ptr_->version = 1;
			ptr_->yawDeg = 38.0;
			ptr_->pitchDeg = 26.0;
			ptr_->zoom = 1.0;
			return true;
		}

		bool open(const std::string& name) {
			close();
#ifdef _WIN32
			handle_ = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name.c_str());
			if (!handle_) return false;
			ptr_ = static_cast<GlMirrorShared*>(MapViewOfFile(handle_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(GlMirrorShared)));
			if (!ptr_) { CloseHandle(handle_); handle_ = nullptr; return false; }
			return ptr_->magic == 0x57584D4Cu;
#else
			(void)name;
			return false;
#endif
		}

		void close() {
#ifdef _WIN32
			if (ptr_) { UnmapViewOfFile(ptr_); ptr_ = nullptr; }
			if (handle_) { CloseHandle(handle_); handle_ = nullptr; }
#endif
		}

		GlMirrorShared* get() const { return ptr_; }

	private:
#ifdef _WIN32
		HANDLE handle_ = nullptr;
#endif
		GlMirrorShared* ptr_ = nullptr;
	};

#if defined(SHOWCASE_HAS_GLFW) || defined(SHOWCASE_HAS_FREEGLUT)
	inline void renderMirrorCadScene(int w, int h, double yawDeg, double pitchDeg, double zoom, bool wireframe, const CadMesh3D& mesh) {
		glViewport(0, 0, (std::max)(1, w), (std::max)(1, h));
		glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glEnable(GL_DEPTH_TEST);

		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		const double aspect = static_cast<double>((std::max)(1, w)) / static_cast<double>((std::max)(1, h));
		const double halfH = 1.35 / (std::max)(0.1, zoom);
		const double halfW = halfH * aspect;
		glOrtho(-halfW, halfW, -halfH, halfH, -10.0, 10.0);

		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		glRotated(pitchDeg, 1.0, 0.0, 0.0);
		glRotated(yawDeg, 0.0, 1.0, 0.0);

		glLineWidth(2.0f);
		glBegin(GL_LINES);
		glColor3f(0.95f, 0.35f, 0.35f); glVertex3d(0, 0, 0); glVertex3d(1.2, 0, 0);
		glColor3f(0.35f, 0.85f, 0.45f); glVertex3d(0, 0, 0); glVertex3d(0, 1.2, 0);
		glColor3f(0.35f, 0.65f, 0.95f); glVertex3d(0, 0, 0); glVertex3d(0, 0, 1.2);
		glEnd();

		glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
		glBegin(GL_TRIANGLES);
		for (const auto& t : mesh.tris) {
			const auto& a = mesh.verts[t.a];
			const auto& b = mesh.verts[t.b];
			const auto& c = mesh.verts[t.c];
			const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
			const double vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
			double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
			const double nl = std::sqrt(nx * nx + ny * ny + nz * nz);
			if (nl > 1e-9) { nx /= nl; ny /= nl; nz /= nl; }
			const double lum = 0.35 + 0.65 * std::abs(nx * 0.4 + ny * 0.75 + nz * 0.52);
			glColor3f(static_cast<float>(0.22 * lum), static_cast<float>(0.62 * lum), static_cast<float>(0.96 * lum));
			glVertex3d(a.x, a.y, a.z);
			glVertex3d(b.x, b.y, b.z);
			glVertex3d(c.x, c.y, c.z);
		}
		glEnd();
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}
#endif

	inline bool maybeRunGlMirrorFromArgs(int argc, wxChar** argv) {
		std::string backend;
		std::string shmName;
		for (int i = 1; i < argc; ++i) {
			const wxString arg(argv[i]);
			if (arg.StartsWith("--gl-mirror=")) backend = arg.Mid(12).ToStdString();
			else if (arg.StartsWith("--shm=")) shmName = arg.Mid(6).ToStdString();
		}
		if (backend.empty() || shmName.empty()) return false;

		GlMirrorMapping map;
		if (!map.open(shmName)) return true;
		GlMirrorShared* shm = map.get();
		const CadMesh3D mesh = makeSampleCadMesh();

#ifdef SHOWCASE_HAS_GLFW
		if (backend == "glfw") {
			if (!glfwInit()) return true;
			GLFWwindow* win = glfwCreateWindow(640, 480, "Autonomous GLFW 3D Mirror (Shared Memory)", nullptr, nullptr);
			if (!win) { glfwTerminate(); return true; }
			glfwMakeContextCurrent(win);
			glfwSwapInterval(1);

			struct GlfwState {
				GlMirrorShared* shm = nullptr;
				double yaw = 38.0, pitch = 26.0, zoom = 1.0;
				bool dragging = false;
				double lastX = 0.0, lastY = 0.0;
				uint64_t seenSeq = 0;
			} st;
			st.shm = shm;
			st.yaw = shm->yawDeg;
			st.pitch = shm->pitchDeg;
			st.zoom = shm->zoom;
			st.seenSeq = shm->seq.load();
			glfwSetWindowUserPointer(win, &st);

			glfwSetMouseButtonCallback(win, [](GLFWwindow* w, int button, int action, int) {
				auto* s = static_cast<GlfwState*>(glfwGetWindowUserPointer(w));
				if (button == GLFW_MOUSE_BUTTON_LEFT) {
					s->dragging = (action == GLFW_PRESS);
					glfwGetCursorPos(w, &s->lastX, &s->lastY);
				}
			});
			glfwSetCursorPosCallback(win, [](GLFWwindow* w, double xpos, double ypos) {
				auto* s = static_cast<GlfwState*>(glfwGetWindowUserPointer(w));
				if (!s->dragging) return;
				s->yaw += (xpos - s->lastX) * 0.6;
				s->pitch = (std::max)(-85.0, (std::min)(85.0, s->pitch + (ypos - s->lastY) * 0.6));
				s->lastX = xpos; s->lastY = ypos;
				s->shm->yawDeg = s->yaw;
				s->shm->pitchDeg = s->pitch;
				s->shm->zoom = s->zoom;
				s->shm->lastWriter = 2;
				s->seenSeq = s->shm->seq.fetch_add(1) + 1;
			});
			glfwSetScrollCallback(win, [](GLFWwindow* w, double, double yoff) {
				auto* s = static_cast<GlfwState*>(glfwGetWindowUserPointer(w));
				const double factor = (yoff > 0.0) ? 1.12 : (1.0 / 1.12);
				s->zoom = (std::max)(0.2, (std::min)(12.0, s->zoom * factor));
				s->shm->yawDeg = s->yaw;
				s->shm->pitchDeg = s->pitch;
				s->shm->zoom = s->zoom;
				s->shm->lastWriter = 2;
				s->seenSeq = s->shm->seq.fetch_add(1) + 1;
			});

			while (!glfwWindowShouldClose(win) && !shm->closeRequested) {
				const uint64_t curSeq = shm->seq.load();
				if (curSeq != st.seenSeq && shm->lastWriter == 1) {
					st.yaw = shm->yawDeg;
					st.pitch = shm->pitchDeg;
					st.zoom = shm->zoom;
					st.seenSeq = curSeq;
				}
				int ww = 640, hh = 480;
				glfwGetFramebufferSize(win, &ww, &hh);
				renderMirrorCadScene(ww, hh, st.yaw, st.pitch, st.zoom, shm->wireframe != 0, mesh);
				glfwSwapBuffers(win);
				glfwPollEvents();
			}
			glfwDestroyWindow(win);
			glfwTerminate();
			return true;
		}
#endif

#ifdef SHOWCASE_HAS_FREEGLUT
		if (backend == "freeglut") {
			static GlMirrorShared* sShm = nullptr;
			static const CadMesh3D* sMesh = nullptr;
			static double sYaw = 38.0, sPitch = 26.0, sZoom = 1.0;
			static bool sDrag = false;
			static int sLastX = 0, sLastY = 0;
			static uint64_t sSeenSeq = 0;

			sShm = shm;
			sMesh = &mesh;
			sYaw = shm->yawDeg;
			sPitch = shm->pitchDeg;
			sZoom = shm->zoom;
			sSeenSeq = shm->seq.load();

			int fakeArgc = 1;
			char appName[] = "wxAppCreator_FreeGLUT";
			char* fakeArgv[] = { appName, nullptr };
			glutInit(&fakeArgc, fakeArgv);
			glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
			glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
			glutInitWindowSize(640, 480);
			glutCreateWindow("Autonomous FreeGLUT 3D Mirror (Shared Memory)");

			glutDisplayFunc([]() {
				const int w = glutGet(GLUT_WINDOW_WIDTH);
				const int h = glutGet(GLUT_WINDOW_HEIGHT);
				renderMirrorCadScene(w, h, sYaw, sPitch, sZoom, sShm && sShm->wireframe != 0, *sMesh);
				glutSwapBuffers();
			});
			glutMouseFunc([](int button, int state, int x, int y) {
				if (button == GLUT_LEFT_BUTTON) {
					sDrag = (state == GLUT_DOWN);
					sLastX = x; sLastY = y;
				}
			});
			glutMotionFunc([](int x, int y) {
				if (!sDrag || !sShm) return;
				sYaw += (x - sLastX) * 0.6;
				sPitch = (std::max)(-85.0, (std::min)(85.0, sPitch + (y - sLastY) * 0.6));
				sLastX = x; sLastY = y;
				sShm->yawDeg = sYaw;
				sShm->pitchDeg = sPitch;
				sShm->zoom = sZoom;
				sShm->lastWriter = 2;
				sSeenSeq = sShm->seq.fetch_add(1) + 1;
				glutPostRedisplay();
			});
			glutMouseWheelFunc([](int, int dir, int, int) {
				if (!sShm) return;
				const double factor = (dir > 0) ? 1.12 : (1.0 / 1.12);
				sZoom = (std::max)(0.2, (std::min)(12.0, sZoom * factor));
				sShm->yawDeg = sYaw;
				sShm->pitchDeg = sPitch;
				sShm->zoom = sZoom;
				sShm->lastWriter = 2;
				sSeenSeq = sShm->seq.fetch_add(1) + 1;
				glutPostRedisplay();
			});
			struct FgTimer {
				static void tick(int) {
					if (!sShm || sShm->closeRequested) {
						glutLeaveMainLoop();
						return;
					}
					const uint64_t curSeq = sShm->seq.load();
					if (curSeq != sSeenSeq && sShm->lastWriter == 1) {
						sYaw = sShm->yawDeg;
						sPitch = sShm->pitchDeg;
						sZoom = sShm->zoom;
						sSeenSeq = curSeq;
						glutPostRedisplay();
					}
					glutTimerFunc(16, FgTimer::tick, 0);
				}
			};
			glutTimerFunc(16, FgTimer::tick, 0);
			glutMainLoop();
			return true;
		}
#endif
		return true;
	}

	class CadPhysicsMediaShowcasePanel : public wxPanel {
	public:
		CadPhysicsMediaShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Graphics (SDL3 / ImGui / Blend2D / Skia / OpenGL), 3D/CAD/Physics (Assimp / Jolt / OCCT / CGAL), Optimizers / Media");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* subBook = new wxNotebook(this, wxID_ANY);

			// ---- Sub-Tab 1: 2D DXF Viewer ----
			{
				auto* p2d = new wxPanel(subBook);
				auto* s2d = new wxBoxSizer(wxVERTICAL);
				auto* bar = new wxBoxSizer(wxHORIZONTAL);
				auto* openDxfBtn = new wxButton(p2d, wxID_ANY, "Open DXF...");
				auto* sampleDxfBtn = new wxButton(p2d, wxID_ANY, "Sample CAD");
				auto* reset2dBtn = new wxButton(p2d, wxID_ANY, "Reset View");
				bar->Add(openDxfBtn, 0, wxRIGHT, 6);
				bar->Add(sampleDxfBtn, 0, wxRIGHT, 6);
				bar->Add(reset2dBtn, 0, wxRIGHT, 12);
				bar->Add(new wxStaticText(p2d, wxID_ANY, "Engine:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
				auto* eng2d = new wxChoice(p2d, wxID_ANY);
				eng2d->Append("wxWidgets Native");
#ifdef SHOWCASE_HAS_SKIA
				eng2d->Append("Skia");
#endif
#ifdef SHOWCASE_HAS_OPENCV_CAD
				eng2d->Append("OpenCV");
#endif
#ifdef SHOWCASE_HAS_BLEND2D
				eng2d->Append("Blend2D");
#endif
				eng2d->SetSelection(0);
				bar->Add(eng2d, 0, wxALIGN_CENTER_VERTICAL);
				s2d->Add(bar, 0, wxEXPAND | wxALL, 6);

				cad2d_ = new Cad2DCanvas(p2d, accent_);
				s2d->Add(cad2d_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
				p2d->SetSizer(s2d);

				openDxfBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
					wxFileDialog dlg(this, "Open 2D DXF Drawing", "", "", "DXF Files (*.dxf)|*.dxf|All Files (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
					if (dlg.ShowModal() == wxID_OK) {
						cad2d_->setDocument(parseDxfFile(dlg.GetPath().ToStdString(), accent_));
					}
				});
				sampleDxfBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
					cad2d_->setDocument(makeSampleDxf(accent_));
				});
				reset2dBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { cad2d_->resetView(); });
				eng2d->Bind(wxEVT_CHOICE, [this, eng2d](wxCommandEvent&) {
					const wxString sel = eng2d->GetStringSelection();
					if (sel == "Skia") cad2d_->setEngine(Cad2DCanvas::Engine::Skia);
					else if (sel == "OpenCV") cad2d_->setEngine(Cad2DCanvas::Engine::OpenCV);
					else if (sel == "Blend2D") cad2d_->setEngine(Cad2DCanvas::Engine::Blend2D);
					else cad2d_->setEngine(Cad2DCanvas::Engine::Native);
				});
				subBook->AddPage(p2d, "2D DXF Viewer");
			}

			// ---- Sub-Tab 2: 3D STEP / Mesh Viewer ----
			{
				auto* p3d = new wxPanel(subBook);
				auto* s3d = new wxBoxSizer(wxVERTICAL);
				auto* bar = new wxBoxSizer(wxHORIZONTAL);
				auto* open3dBtn = new wxButton(p3d, wxID_ANY, "Open STEP / 3D...");
				auto* sample3dBtn = new wxButton(p3d, wxID_ANY, "Sample Part");
				auto* wfChk = new wxCheckBox(p3d, wxID_ANY, "Wireframe");
				bar->Add(open3dBtn, 0, wxRIGHT, 6);
				bar->Add(sample3dBtn, 0, wxRIGHT, 6);
				bar->Add(wfChk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
				bar->Add(new wxStaticText(p3d, wxID_ANY, "3D Engine:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
				auto* eng3d = new wxChoice(p3d, wxID_ANY);
				eng3d->Append("wxWidgets Native");
#ifdef SHOWCASE_HAS_OPENCV_CAD
				eng3d->Append("OpenCV");
#endif
#ifdef SHOWCASE_HAS_WXGL
				eng3d->Append("OpenGL (wxGLCanvas)");
#endif
				eng3d->SetSelection(0);
				bar->Add(eng3d, 0, wxALIGN_CENTER_VERTICAL);
				s3d->Add(bar, 0, wxEXPAND | wxALL, 6);

				auto* mirrorBar = new wxBoxSizer(wxHORIZONTAL);
				mirrorBar->Add(new wxStaticText(p3d, wxID_ANY, "Autonomous Mirror (Child Process):"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
				auto* mirrorChoice = new wxChoice(p3d, wxID_ANY);
#ifdef SHOWCASE_HAS_GLFW
				mirrorChoice->Append("GLFW");
#endif
#ifdef SHOWCASE_HAS_FREEGLUT
				mirrorChoice->Append("FreeGLUT");
#endif
				if (mirrorChoice->GetCount() == 0) mirrorChoice->Append("(Enable GLFW or FreeGLUT)");
				mirrorChoice->SetSelection(0);
				auto* launchMirrorBtn = new wxButton(p3d, wxID_ANY, "Launch Mirror");
				auto* stopMirrorBtn = new wxButton(p3d, wxID_ANY, "Stop Mirror");
				if (mirrorChoice->GetString(0).StartsWith("(")) {
					launchMirrorBtn->Enable(false);
					stopMirrorBtn->Enable(false);
				}
				mirrorBar->Add(mirrorChoice, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
				mirrorBar->Add(launchMirrorBtn, 0, wxRIGHT, 6);
				mirrorBar->Add(stopMirrorBtn, 0);
				s3d->Add(mirrorBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

				mesh3d_ = makeSampleCadMesh();
				cad3dSoft_ = new Cad3DSoftCanvas(p3d, accent_);
				cad3dSoft_->setMesh(&mesh3d_);
				s3d->Add(cad3dSoft_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
#ifdef SHOWCASE_HAS_WXGL
				cad3dGl_ = new Cad3DGlCanvas(p3d, accent_);
				cad3dGl_->setMesh(&mesh3d_);
				cad3dGl_->Hide();
				s3d->Add(cad3dGl_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
#endif
				p3d->SetSizer(s3d);

				auto pushCamToMirror = [this](double y, double p, double z) {
					if (auto* shm = mirrorMap_.get()) {
						shm->yawDeg = y;
						shm->pitchDeg = p;
						shm->zoom = z;
						shm->lastWriter = 1;
						mirrorSeenSeq_ = shm->seq.fetch_add(1) + 1;
					}
				};
				cad3dSoft_->onCameraChanged = pushCamToMirror;
#ifdef SHOWCASE_HAS_WXGL
				if (cad3dGl_) cad3dGl_->onCameraChanged = pushCamToMirror;
#endif

				launchMirrorBtn->Bind(wxEVT_BUTTON, [this, mirrorChoice, wfChk](wxCommandEvent&) {
					stopMirror();
					const wxString sel = mirrorChoice->GetStringSelection();
					std::string backend;
					if (sel == "GLFW") backend = "glfw";
					else if (sel == "FreeGLUT") backend = "freeglut";
					if (backend.empty()) return;

					static std::atomic<unsigned> sMirrorCounter{ 0 };
					const unsigned id = ++sMirrorCounter;
					const std::string shmName = "wxac_gl_mirror_" + std::to_string(wxGetProcessId()) + "_" + std::to_string(id);
					if (!mirrorMap_.create(shmName)) {
						if (out_) out_->AppendText("\n[Mirror] Failed to create shared memory mapping.");
						return;
					}
					if (auto* shm = mirrorMap_.get()) {
						shm->yawDeg = cad3dSoft_->yaw();
						shm->pitchDeg = cad3dSoft_->pitch();
						shm->zoom = cad3dSoft_->zoom();
						shm->wireframe = wfChk->GetValue() ? 1 : 0;
						shm->lastWriter = 1;
						mirrorSeenSeq_ = shm->seq.fetch_add(1) + 1;
					}
					const wxString exePath = wxStandardPaths::Get().GetExecutablePath();
					const wxString cmd = wxString::Format("\"%s\" --gl-mirror=%s --shm=%s",
						exePath, wxString::FromUTF8(backend), wxString::FromUTF8(shmName));
					mirrorPid_ = wxExecute(cmd, wxEXEC_ASYNC);
					if (mirrorPid_ != 0) {
						mirrorTimer_.Start(16);
						if (out_) out_->AppendText("\n[Mirror] Launched autonomous " + sel + " process (PID=" + wxString::Format("%ld", mirrorPid_) + ")");
					}
				});
				stopMirrorBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { stopMirror(); });

				mirrorTimer_.SetOwner(this);
				Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
					auto* shm = mirrorMap_.get();
					if (!shm) { mirrorTimer_.Stop(); return; }
					const uint64_t cur = shm->seq.load();
					if (cur != mirrorSeenSeq_ && shm->lastWriter == 2) {
						mirrorSeenSeq_ = cur;
						cad3dSoft_->setCamera(shm->yawDeg, shm->pitchDeg, shm->zoom);
#ifdef SHOWCASE_HAS_WXGL
						if (cad3dGl_) cad3dGl_->setCamera(shm->yawDeg, shm->pitchDeg, shm->zoom);
#endif
					}
				}, mirrorTimer_.GetId());

				open3dBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
					wxFileDialog dlg(this, "Open 3D STEP or Mesh", "", "",
						"CAD & 3D (*.step;*.stp;*.obj;*.stl;*.ply;*.gltf;*.glb;*.fbx)|*.step;*.stp;*.obj;*.stl;*.ply;*.gltf;*.glb;*.fbx|All Files (*.*)|*.*",
						wxFD_OPEN | wxFD_FILE_MUST_EXIST);
					if (dlg.ShowModal() != wxID_OK) return;
					load3DFile(dlg.GetPath().ToStdString());
				});
				sample3dBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
					mesh3d_ = makeSampleCadMesh();
					refresh3DMesh();
				});
				wfChk->Bind(wxEVT_CHECKBOX, [this, wfChk](wxCommandEvent&) {
					cad3dSoft_->setWireframe(wfChk->GetValue());
#ifdef SHOWCASE_HAS_WXGL
					if (cad3dGl_) cad3dGl_->setWireframe(wfChk->GetValue());
#endif
					if (auto* shm = mirrorMap_.get()) {
						shm->wireframe = wfChk->GetValue() ? 1 : 0;
						shm->lastWriter = 1;
						mirrorSeenSeq_ = shm->seq.fetch_add(1) + 1;
					}
				});
				eng3d->Bind(wxEVT_CHOICE, [this, eng3d, p3d](wxCommandEvent&) {
					const wxString sel = eng3d->GetStringSelection();
#ifdef SHOWCASE_HAS_WXGL
					if (sel.StartsWith("OpenGL")) {
						if (cad3dGl_) {
							cad3dGl_->setCamera(cad3dSoft_->yaw(), cad3dSoft_->pitch(), cad3dSoft_->zoom());
							cad3dSoft_->Hide();
							cad3dGl_->Show();
							p3d->Layout();
						}
						return;
					}
					if (cad3dGl_ && cad3dGl_->IsShown()) {
						cad3dSoft_->setCamera(cad3dGl_->yaw(), cad3dGl_->pitch(), cad3dGl_->zoom());
						cad3dGl_->Hide();
						cad3dSoft_->Show();
						p3d->Layout();
					}
#endif
					cad3dSoft_->setEngine(sel == "OpenCV" ? Cad3DSoftCanvas::Engine::OpenCV : Cad3DSoftCanvas::Engine::Native);
				});
				subBook->AddPage(p3d, "3D STEP / Mesh Viewer");
			}

			// ---- Sub-Tab 3: Diagnostics & Console ----
			{
				auto* pDiag = new wxPanel(subBook);
				auto* sDiag = new wxBoxSizer(wxVERTICAL);
				auto* btns = new wxBoxSizer(wxHORIZONTAL);
				auto* allBtn = new wxButton(pDiag, wxID_ANY, "Run All Demos");
				auto* gfxBtn = new wxButton(pDiag, wxID_ANY, "SDL3 / ImGui / Blend2D / Skia / GL");
				auto* cadBtn = new wxButton(pDiag, wxID_ANY, "Assimp / Jolt / OCCT / CGAL");
				auto* optBtn = new wxButton(pDiag, wxID_ANY, "Ceres / NLopt / HDF5 / FFmpeg / Audio");
				btns->Add(allBtn, 0, wxRIGHT, 6);
				btns->Add(gfxBtn, 0, wxRIGHT, 6);
				btns->Add(cadBtn, 0, wxRIGHT, 6);
				btns->Add(optBtn, 0);
				sDiag->Add(btns, 0, wxEXPAND | wxALL, 6);

				previewBmp_ = new wxStaticBitmap(pDiag, wxID_ANY, wxBitmap(360, 88));
				sDiag->Add(previewBmp_, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

				out_ = new wxTextCtrl(pDiag, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
				out_->SetFont(mono_);
				sDiag->Add(out_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
				pDiag->SetSizer(sDiag);

				allBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runAll(); });
				gfxBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runGraphicsDemo())); });
				cadBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runCadPhysicsDemo())); });
				optBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { out_->SetValue(wxString::FromUTF8(runOptimMediaDemo())); });
				subBook->AddPage(pDiag, "Diagnostics & Console");
			}

			root->Add(subBook, 1, wxEXPAND | wxALL, 6);
			SetSizer(root);
			runAll();
		}

	private:
		void refresh3DMesh() {
			if (cad3dSoft_) cad3dSoft_->setMesh(&mesh3d_);
#ifdef SHOWCASE_HAS_WXGL
			if (cad3dGl_) cad3dGl_->setMesh(&mesh3d_);
#endif
		}

		void load3DFile(const std::string& path) {
			std::string ext = std::filesystem::path(path).extension().string();
			std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			if (ext == ".step" || ext == ".stp") {
#ifdef SHOWCASE_HAS_OCCT
				const auto occt = showcase::occtLoadStepMesh(path);
				if (!occt.triangles.empty()) {
					CadMesh3D m;
					m.sourceLabel = wxString::FromUTF8(std::filesystem::path(path).filename().string());
					m.verts.reserve(occt.vertices.size());
					for (const auto& v : occt.vertices) m.verts.push_back({ v.x, v.y, v.z });
					m.tris.reserve(occt.triangles.size());
					for (const auto& t : occt.triangles) m.tris.push_back({ t.a, t.b, t.c });
					m.normalizeUnit();
					mesh3d_ = std::move(m);
					refresh3DMesh();
					out_->AppendText("\n" + wxString::FromUTF8(occt.status));
					return;
				}
				out_->AppendText("\n" + wxString::FromUTF8(occt.status));
				return;
#else
				out_->AppendText("\n[OpenCASCADE] not enabled/installed for STEP files.");
				return;
#endif
			}
#ifdef SHOWCASE_HAS_ASSIMP
			Assimp::Importer imp;
			const aiScene* sc = imp.ReadFile(path, aiProcess_Triangulate | aiProcess_JoinIdenticalVertices);
			if (sc && sc->mNumMeshes > 0) {
				CadMesh3D m;
				m.sourceLabel = wxString::FromUTF8(std::filesystem::path(path).filename().string());
				for (unsigned mi = 0; mi < sc->mNumMeshes; ++mi) {
					const aiMesh* am = sc->mMeshes[mi];
					const unsigned int base = static_cast<unsigned int>(m.verts.size());
					for (unsigned vi = 0; vi < am->mNumVertices; ++vi) {
						m.verts.push_back({ am->mVertices[vi].x, am->mVertices[vi].y, am->mVertices[vi].z });
					}
					for (unsigned fi = 0; fi < am->mNumFaces; ++fi) {
						const aiFace& f = am->mFaces[fi];
						if (f.mNumIndices >= 3) {
							m.tris.push_back({ base + f.mIndices[0], base + f.mIndices[1], base + f.mIndices[2] });
						}
					}
				}
				m.normalizeUnit();
				mesh3d_ = std::move(m);
				refresh3DMesh();
				out_->AppendText(wxString::Format("\n[Assimp] Loaded %s (%zu verts, %zu tris)",
					mesh3d_.sourceLabel, mesh3d_.verts.size(), mesh3d_.tris.size()));
			}
#endif
		}

		void runAll() {
			std::ostringstream ss;
			ss << runGraphicsDemo() << "\n"
			   << runCadPhysicsDemo() << "\n"
			   << runOptimMediaDemo();
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		std::string runGraphicsDemo() {
			std::ostringstream ss;
			ss << "=== Graphics / UI / 2D Engines / OpenGL ===\n";
#ifdef SHOWCASE_HAS_WXGL
			ss << "[wxGLCanvas] enabled (OpenGL viewport ready)\n";
#endif
#ifdef SHOWCASE_HAS_GLEW
			{
				const GLubyte* gv = glewGetString(GLEW_VERSION);
				ss << "[GLEW] v" << (gv ? reinterpret_cast<const char*>(gv) : "unknown") << " linked\n";
			}
#endif
#ifdef SHOWCASE_HAS_FREEGLUT
			ss << "[FreeGLUT] GLUT_API=" << GLUT_API_VERSION << " (autonomous mirror supported)\n";
#endif
#ifdef SHOWCASE_HAS_GLFW
			ss << "[GLFW] " << (glfwGetVersionString() ? glfwGetVersionString() : "unknown")
			   << " (autonomous mirror supported)\n";
#endif
#ifdef SHOWCASE_HAS_SDL3
			{
				const int v = SDL_GetVersion();
				ss << "[SDL3] version=" << SDL_VERSIONNUM_MAJOR(v) << "." << SDL_VERSIONNUM_MINOR(v) << "."
				   << SDL_VERSIONNUM_MICRO(v) << " videoDrivers=" << SDL_GetNumVideoDrivers()
				   << " audioDrivers=" << SDL_GetNumAudioDrivers()
				   << " cpus=" << SDL_GetNumLogicalCPUCores()
				   << " ramMB=" << SDL_GetSystemRAM() << "\n";
			}
#else
			ss << "[SDL3] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_IMGUI
			{
				ImGuiContext* prev = ImGui::GetCurrentContext();
				ImGuiContext* ctx = ImGui::CreateContext();
				ImGui::SetCurrentContext(ctx);
				ImGuiIO& io = ImGui::GetIO();
				io.DisplaySize = ImVec2(640.0f, 360.0f);
				io.Fonts->Build();
				ImGui::NewFrame();
				ImGui::Begin("Offscreen Demo");
				ImGui::Text("Hello Dear ImGui %s", ImGui::GetVersion());
				ImGui::Button("OK");
				ImGui::End();
				ImGui::Render();
				ImDrawData* dd = ImGui::GetDrawData();
				ss << "[Dear ImGui v" << ImGui::GetVersion() << "] offscreen DrawLists="
				   << (dd ? dd->CmdListsCount : 0) << ", totalVtx=" << (dd ? dd->TotalVtxCount : 0) << "\n";
				ImGui::DestroyContext(ctx);
				ImGui::SetCurrentContext(prev);
			}
#else
			ss << "[Dear ImGui] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_BLEND2D
			{
				const int W = 360, H = 88;
				BLImage img(W, H, BL_FORMAT_PRGB32);
				BLContext bctx(img);
				bctx.setCompOp(BL_COMP_OP_SRC_COPY);
				bctx.fillAll(BLRgba32(0xFF181C24u));
				bctx.setCompOp(BL_COMP_OP_SRC_OVER);
				BLGradient grad(BLLinearGradientValues(0, 0, W, H));
				grad.addStop(0.0, BLRgba32(0xFF2563EBu));
				grad.addStop(1.0, BLRgba32(0xFF22D3EEu));
				bctx.fillRoundRect(12.0, 12.0, W - 24.0, H - 24.0, 14.0, grad);
				bctx.strokeCircle(W * 0.5, H * 0.5, 24.0, BLRgba32(0xFFFFFFFFu));
				bctx.end();

				BLImageData data{};
				img.getData(&data);
				wxImage wxImg(W, H);
				unsigned char* rgb = wxImg.GetData();
				for (int y = 0; y < H; ++y) {
					const uint8_t* row = static_cast<const uint8_t*>(data.pixelData) + y * data.stride;
					for (int x = 0; x < W; ++x) {
						rgb[(y * W + x) * 3 + 0] = row[x * 4 + 2];
						rgb[(y * W + x) * 3 + 1] = row[x * 4 + 1];
						rgb[(y * W + x) * 3 + 2] = row[x * 4 + 0];
					}
				}
				previewBmp_->SetBitmap(wxBitmap(wxImg));
				ss << "[Blend2D] rendered " << W << "x" << H << " gradient vector canvas into preview bitmap\n";
			}
#else
			ss << "[Blend2D] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_SKIA
			{
				auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(128, 64));
				if (surf) {
					SkCanvas* cv = surf->getCanvas();
					cv->clear(SK_ColorDKGRAY);
					SkPaint p;
					p.setAntiAlias(true);
					p.setColor(SK_ColorCYAN);
					cv->drawCircle(64.0f, 32.0f, 20.0f, p);
					ss << "[Skia] raster 128x64 surface drawn cleanly\n";
				}
			}
#else
			ss << "[Skia] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runCadPhysicsDemo() const {
			std::ostringstream ss;
			ss << "=== 3D / CAD / Physics ===\n";
#ifdef SHOWCASE_HAS_ASSIMP
			{
				const std::string obj =
					"v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
				Assimp::Importer imp;
				const aiScene* scene = imp.ReadFileFromMemory(obj.data(), obj.size(), aiProcess_Triangulate, "obj");
				ss << "[Assimp " << aiGetVersionMajor() << "." << aiGetVersionMinor() << "] parsed OBJ meshes="
				   << (scene ? scene->mNumMeshes : 0) << ", vertices="
				   << (scene && scene->mNumMeshes > 0 ? scene->mMeshes[0]->mNumVertices : 0) << "\n";
			}
#else
			ss << "[Assimp] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_JOLT
			{
				JoltGlue::ensureRegistered();
				JPH::TempAllocatorImpl tempAlloc(2 * 1024 * 1024);
				JPH::JobSystemThreadPool jobs(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, 1);
				JoltGlue::BPLayerInterfaceImpl bp;
				JoltGlue::ObjVsBPLayerFilter objBpFilter;
				JoltGlue::ObjLayerPairFilter pairFilter;
				JPH::PhysicsSystem phys;
				phys.Init(128, 0, 128, 128, bp, objBpFilter, pairFilter);
				auto& bi = phys.GetBodyInterface();
				auto floorId = bi.CreateAndAddBody(
					JPH::BodyCreationSettings(new JPH::BoxShape(JPH::Vec3(50, 1, 50)), JPH::RVec3(0, -1, 0),
						JPH::Quat::sIdentity(), JPH::EMotionType::Static, JoltGlue::Layers::NON_MOVING),
					JPH::EActivation::DontActivate);
				auto ballId = bi.CreateAndAddBody(
					JPH::BodyCreationSettings(new JPH::SphereShape(0.5f), JPH::RVec3(0, 10, 0),
						JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, JoltGlue::Layers::MOVING),
					JPH::EActivation::Activate);
				for (int step = 0; step < 30; ++step) phys.Update(1.0f / 60.0f, 1, &tempAlloc, &jobs);
				const JPH::RVec3 pos = bi.GetCenterOfMassPosition(ballId);
				ss << "[JoltPhysics] sphere dropped from Y=10.0 for 0.5s -> Y=" << pos.GetY() << "\n";
				bi.RemoveBody(ballId); bi.DestroyBody(ballId);
				bi.RemoveBody(floorId); bi.DestroyBody(floorId);
			}
#else
			ss << "[JoltPhysics] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_OCCT
			ss << showcase::occtRunBoxVolumeDemo();
#else
			ss << "[OpenCASCADE] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_CGAL
			{
				using K = CGAL::Simple_cartesian<double>;
				using Pt = K::Point_2;
				std::vector<Pt> pts{ Pt(0, 0), Pt(2, 0), Pt(1, 0.5), Pt(2, 2), Pt(0, 2) };
				std::vector<Pt> hull;
				CGAL::convex_hull_2(pts.begin(), pts.end(), std::back_inserter(hull));
				ss << "[CGAL] convex_hull_2 of 5 points -> " << hull.size() << " hull vertices\n";
			}
#else
			ss << "[CGAL] not enabled/installed\n";
#endif
			return ss.str();
		}

		std::string runOptimMediaDemo() const {
			std::ostringstream ss;
			ss << "=== Optimization, Scientific Data & Multimedia ===\n";
#ifdef SHOWCASE_HAS_CERES
#if defined(_MSC_VER) && defined(_DEBUG)
			ss << "[Ceres Solver] skipped in MSVC Debug build (Ceres/Abseil libs are Release /MD; run Release config to execute).\n";
#else
			{
				double x = 0.5;
				ceres::Problem problem;
				problem.AddResidualBlock(new ceres::AutoDiffCostFunction<SimpleQuadraticCost, 1, 1>(new SimpleQuadraticCost()), nullptr, &x);
				ceres::Solver::Options opts;
				opts.minimizer_progress_to_stdout = false;
				ceres::Solver::Summary summary;
				ceres::Solve(opts, &problem, &summary);
				ss << "[Ceres Solver] minimized (10-x)^2 -> x=" << x << " finalCost=" << summary.final_cost << "\n";
			}
#endif
#else
			ss << "[Ceres Solver] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_NLOPT
			{
				nlopt::opt opt(nlopt::LN_COBYLA, 2);
				opt.set_min_objective(nloptObjective, nullptr);
				opt.set_xtol_rel(1e-6);
				std::vector<double> x{ 0.0, 0.0 };
				double minf = 0.0;
				opt.optimize(x, minf);
				ss << "[NLopt] min=(" << x[0] << ", " << x[1] << ") f=" << minf << "\n";
			}
#else
			ss << "[NLopt] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_HDF5
			try {
				std::error_code ec;
				const auto path = std::filesystem::temp_directory_path(ec) / "wac_hdf5_demo.h5";
				{
					HighFive::File file(path.string(), HighFive::File::Overwrite);
					std::vector<double> data{ 1.5, 2.5, 3.5, 4.5 };
					file.createDataSet("/metrics/samples", data);
				}
				{
					HighFive::File file(path.string(), HighFive::File::ReadOnly);
					std::vector<double> loaded;
					file.getDataSet("/metrics/samples").read(loaded);
					ss << "[HDF5 + HighFive] wrote/read " << loaded.size() << " doubles in " << path.filename().string() << "\n";
				}
				std::filesystem::remove(path, ec);
			} catch (const std::exception& ex) {
				ss << "[HDF5] error: " << ex.what() << "\n";
			}
#else
			ss << "[HDF5] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_FFMPEG
			{
				const unsigned avcVer = avcodec_version();
				void* opaque = nullptr;
				int nDecoders = 0, nEncoders = 0;
				while (const AVCodec* c = av_codec_iterate(&opaque)) {
					if (av_codec_is_decoder(c)) ++nDecoders;
					if (av_codec_is_encoder(c)) ++nEncoders;
				}
				ss << "[FFmpeg " << av_version_info() << "] libavcodec="
				   << ((avcVer >> 16) & 0xff) << "." << ((avcVer >> 8) & 0xff) << "." << (avcVer & 0xff)
				   << " decoders=" << nDecoders << " encoders=" << nEncoders << "\n";
			}
#else
			ss << "[FFmpeg] not enabled/installed\n";
#endif
#ifdef SHOWCASE_HAS_MINIAUDIO
			{
				ma_waveform_config cfg = ma_waveform_config_init(ma_format_f32, 1, 48000, ma_waveform_type_sine, 0.2, 440.0);
				ma_waveform wave{};
				if (ma_waveform_init(&cfg, &wave) == MA_SUCCESS) {
					std::vector<float> pcm(480);
					ma_uint64 framesRead = 0;
					ma_waveform_read_pcm_frames(&wave, pcm.data(), 480, &framesRead);
					ma_waveform_uninit(&wave);
					ss << "[miniaudio " << MA_VERSION_STRING << "] synthesized " << framesRead << " frames of 440Hz sine PCM\n";
				}
			}
#else
			ss << "[miniaudio] not enabled/installed\n";
#endif
			return ss.str();
		}

		void stopMirror() {
			mirrorTimer_.Stop();
			if (auto* shm = mirrorMap_.get()) {
				shm->closeRequested = 1;
				shm->seq.fetch_add(1);
			}
			mirrorMap_.close();
			mirrorPid_ = 0;
		}

		~CadPhysicsMediaShowcasePanel() override {
			stopMirror();
		}

		wxColour accent_;
		wxFont mono_;
		Cad2DCanvas* cad2d_ = nullptr;
		Cad3DSoftCanvas* cad3dSoft_ = nullptr;
#ifdef SHOWCASE_HAS_WXGL
		Cad3DGlCanvas* cad3dGl_ = nullptr;
#endif
		CadMesh3D mesh3d_;
		GlMirrorMapping mirrorMap_;
		wxTimer mirrorTimer_;
		uint64_t mirrorSeenSeq_ = 0;
		long mirrorPid_ = 0;
		wxStaticBitmap* previewBmp_ = nullptr;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::CadPhysicsMediaUI
