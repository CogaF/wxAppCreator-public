#pragma once
// Copyright (C) 2026 Fation Coga. All rights reserved.
// Dedicated OpenCV 2D Primitives, 3D Geometry & Math Graphics Showcase Panel for ModuleShowcaseTabs.h.

#include <wx/wx.h>
#include <wx/clipbrd.h>
#include <wx/dcbuffer.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/notebook.h>
#include <wx/splitter.h>
#include <wx/stdpaths.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4100 4127 4244 4267 4458 4996)
#endif

#if defined(APP_WITH_OPENCV) && __has_include(<opencv2/core.hpp>) && __has_include(<opencv2/imgproc.hpp>)
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#if __has_include(<opencv2/imgcodecs.hpp>)
#include <opencv2/imgcodecs.hpp>
#define SHOWCASE_HAS_OPENCV_IMGCODECS 1
#endif
#define SHOWCASE_HAS_OPENCV_PANEL_LIB 1
#endif

#if defined(APP_WITH_TESSERACT) && __has_include(<tesseract/baseapi.h>) && __has_include(<leptonica/allheaders.h>)
#include <tesseract/baseapi.h>
#include <leptonica/allheaders.h>
#define SHOWCASE_HAS_TESSERACT_LIB 1
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace ModuleShowcase::OpenCvUI {

#ifdef SHOWCASE_HAS_OPENCV_PANEL_LIB

	class OpenCvCanvas : public wxPanel {
	public:
		enum class SceneMode {
			Primitives2D = 0,
			Pyramid3D,
			CubeOctahedron3D,
			TetraHelix3D,
			Math2DGraphs,
			SurfaceSinc3D,
			SurfaceWave3D
		};

		std::function<void(const wxString&)> onStatsUpdated;

		explicit OpenCvCanvas(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE | wxFULL_REPAINT_ON_RESIZE),
			  accent_(accent),
			  animTimer_(this) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			Bind(wxEVT_PAINT, &OpenCvCanvas::onPaint, this);
			Bind(wxEVT_SIZE, [this](wxSizeEvent& e) { Refresh(false); e.Skip(); });
			Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) {
				SetFocus();
				dragging_ = true;
				lastMouse_ = e.GetPosition();
				if (!HasCapture()) CaptureMouse();
			});
			Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
				if (dragging_) {
					dragging_ = false;
					if (HasCapture()) ReleaseMouse();
				}
			});
			Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
				if (!dragging_ || !e.Dragging()) return;
				const wxPoint d = e.GetPosition() - lastMouse_;
				lastMouse_ = e.GetPosition();
				yawDeg_ -= d.x * 0.65;
				pitchDeg_ = std::clamp(pitchDeg_ - d.y * 0.55, -89.0, 89.0);
				Refresh(false);
			});
			Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
				if (e.GetWheelRotation() > 0) zoom_ *= 1.15;
				else if (e.GetWheelRotation() < 0) zoom_ /= 1.15;
				zoom_ = std::clamp(zoom_, 0.2, 20.0);
				Refresh(false);
			});
			Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
				yawDeg_ += 1.6;
				if (yawDeg_ >= 360.0) yawDeg_ -= 360.0;
				Refresh(false);
			}, animTimer_.GetId());
		}

		~OpenCvCanvas() override {
			animTimer_.Stop();
		}

		void setSceneMode(SceneMode m) { scene_ = m; Refresh(false); }
		void setWireframe(bool w) { wireframe_ = w; Refresh(false); }
		void setCannyOverlay(bool c) { canny_ = c; Refresh(false); }
		void setAutoRotate(bool on) {
			if (on) animTimer_.Start(40);
			else animTimer_.Stop();
		}
		void resetView() {
			yawDeg_ = 36.0;
			pitchDeg_ = 26.0;
			zoom_ = 1.0;
			Refresh(false);
		}

	private:
		struct Vec3 { double x, y, z; };
		struct ProjPt { double x, y, depth; };

		static cv::Scalar bgrFromWx(const wxColour& c) {
			return cv::Scalar(c.Blue(), c.Green(), c.Red());
		}

		static cv::Scalar heatColorBgr(double t) {
			t = std::clamp(t, 0.0, 1.0);
			const double r = std::clamp(1.5 - std::abs(4.0 * t - 3.0), 0.0, 1.0);
			const double g = std::clamp(1.5 - std::abs(4.0 * t - 2.0), 0.0, 1.0);
			const double b = std::clamp(1.5 - std::abs(4.0 * t - 1.0), 0.0, 1.0);
			return cv::Scalar(static_cast<int>(b * 240), static_cast<int>(g * 240), static_cast<int>(r * 240));
		}

		ProjPt project3D(const Vec3& v, int w, int h, double scale) const {
			const double yaw = yawDeg_ * (3.14159265358979323846 / 180.0);
			const double pitch = pitchDeg_ * (3.14159265358979323846 / 180.0);
			const double cy = std::cos(yaw), sy = std::sin(yaw);
			const double cp = std::cos(pitch), sp = std::sin(pitch);

			const double x1 = v.x * cy - v.y * sy;
			const double y1 = v.x * sy + v.y * cy;
			const double y2 = y1 * cp - v.z * sp;
			const double z2 = y1 * sp + v.z * cp;

			const double span = (std::min)(w, h) * 0.28 * zoom_ * scale;
			const double persp = 4.2 / (std::max)(0.6, 4.2 - y2 * 0.35);
			return { w * 0.5 + x1 * span * persp, h * 0.53 - z2 * span * persp, y2 };
		}

		struct Face3D {
			std::vector<cv::Point> pts;
			cv::Scalar fill;
			cv::Scalar edge;
			double depth = 0.0;
		};

		struct CvTextOverlay { wxString text; int x; int y; wxColour col; };

		void drawAxes3D(cv::Mat& img, int w, int h, double len, bool dark, std::vector<CvTextOverlay>& overlays) const {
			const ProjPt o = project3D({ 0, 0, 0 }, w, h, 1.0);
			const ProjPt px = project3D({ len, 0, 0 }, w, h, 1.0);
			const ProjPt py = project3D({ 0, len, 0 }, w, h, 1.0);
			const ProjPt pz = project3D({ 0, 0, len }, w, h, 1.0);
			const cv::Point po(static_cast<int>(std::lround(o.x)), static_cast<int>(std::lround(o.y)));
			const cv::Point ppx(static_cast<int>(std::lround(px.x)), static_cast<int>(std::lround(px.y)));
			const cv::Point ppy(static_cast<int>(std::lround(py.x)), static_cast<int>(std::lround(py.y)));
			const cv::Point ppz(static_cast<int>(std::lround(pz.x)), static_cast<int>(std::lround(pz.y)));

			cv::arrowedLine(img, po, ppx, cv::Scalar(80, 90, 240), 2, cv::LINE_AA, 0, 0.08);
			cv::arrowedLine(img, po, ppy, cv::Scalar(90, 210, 90), 2, cv::LINE_AA, 0, 0.08);
			cv::arrowedLine(img, po, ppz, cv::Scalar(240, 160, 70), 2, cv::LINE_AA, 0, 0.08);

			const wxColour txtWx = dark ? wxColour(225, 232, 240) : wxColour(35, 42, 55);
			overlays.push_back({ "X", ppx.x + 6, ppx.y - 6, txtWx });
			overlays.push_back({ "Y", ppy.x + 6, ppy.y - 6, txtWx });
			overlays.push_back({ "Z", ppz.x + 6, ppz.y - 14, txtWx });
		}

		void appendPolyhedron(std::vector<Face3D>& faces, const std::vector<Vec3>& verts,
			const std::vector<std::vector<int>>& idxFaces, const std::vector<cv::Scalar>& colors,
			const cv::Scalar& edgeCol, int w, int h, double scale) const {
			for (size_t fi = 0; fi < idxFaces.size(); ++fi) {
				const auto& f = idxFaces[fi];
				Face3D out;
				double dsum = 0.0;
				for (int vi : f) {
					const ProjPt p = project3D(verts[static_cast<size_t>(vi)], w, h, scale);
					out.pts.emplace_back(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)));
					dsum += p.depth;
				}
				out.depth = dsum / static_cast<double>(f.size());
				out.fill = colors[fi % colors.size()];
				out.edge = edgeCol;
				faces.push_back(std::move(out));
			}
		}

		void renderFaces(cv::Mat& img, std::vector<Face3D>& faces) const {
			std::sort(faces.begin(), faces.end(), [](const Face3D& a, const Face3D& b) { return a.depth < b.depth; });
			for (const auto& f : faces) {
				if (f.pts.size() < 3) continue;
				if (!wireframe_) {
					cv::fillConvexPoly(img, f.pts, f.fill, cv::LINE_AA);
				}
				cv::polylines(img, f.pts, true, wireframe_ ? f.fill : f.edge, wireframe_ ? 2 : 1, cv::LINE_AA);
			}
		}

		void renderPrimitives2D(cv::Mat& img, int w, int h, bool dark, int& primCount, std::vector<CvTextOverlay>& overlays) const {
			const cv::Scalar ink = dark ? cv::Scalar(230, 236, 244) : cv::Scalar(28, 35, 48);
			const cv::Scalar sub = dark ? cv::Scalar(70, 80, 98) : cv::Scalar(205, 213, 225);

			// Background grid
			for (int x = 32; x < w; x += 40) cv::line(img, { x, 0 }, { x, h }, sub, 1);
			for (int y = 32; y < h; y += 40) cv::line(img, { 0, y }, { w, y }, sub, 1);

			// Gradient bar
			const int barW = (std::max)(120, w / 3);
			for (int i = 0; i < barW; ++i) {
				const double t = static_cast<double>(i) / (std::max)(1, barW - 1);
				cv::line(img, { 24 + i, 26 }, { 24 + i, 44 }, heatColorBgr(t), 1);
			}
			cv::rectangle(img, { 24, 26 }, { 24 + barW, 44 }, ink, 1, cv::LINE_AA);
			overlays.push_back({ "OpenCV 2D Primitives & Geometry", 24, 54, dark ? wxColour(244, 236, 230) : wxColour(48, 35, 28) });
			primCount += 3;

			// Rotated rectangle + filled circle + ellipse
			const int cx1 = w / 5;
			const int cy1 = h / 2;
			cv::RotatedRect rr(cv::Point2f(static_cast<float>(cx1), static_cast<float>(cy1)),
				cv::Size2f(static_cast<float>((std::min)(w, h) * 0.22), static_cast<float>((std::min)(w, h) * 0.13)), 28.0f);
			cv::Point2f rpts[4];
			rr.points(rpts);
			std::vector<cv::Point> rpoly;
			for (int i = 0; i < 4; ++i) rpoly.emplace_back(static_cast<int>(rpts[i].x), static_cast<int>(rpts[i].y));
			if (!wireframe_) cv::fillConvexPoly(img, rpoly, cv::Scalar(235, 145, 55), cv::LINE_AA);
			cv::polylines(img, rpoly, true, ink, 2, cv::LINE_AA);
			cv::circle(img, { cx1, cy1 - h / 4 }, (std::max)(18, (std::min)(w, h) / 14), cv::Scalar(80, 195, 110), wireframe_ ? 2 : -1, cv::LINE_AA);
			cv::ellipse(img, { cx1, cy1 + h / 4 }, { (std::max)(28, w / 12), (std::max)(16, h / 18) }, -18.0, 0.0, 300.0,
				cv::Scalar(95, 110, 240), wireframe_ ? 2 : -1, cv::LINE_AA);
			primCount += 3;

			// 5-point Star polygon
			const int cx2 = w / 2;
			const int cy2 = h / 2;
			const double rOut = (std::min)(w, h) * 0.18;
			const double rIn = rOut * 0.42;
			std::vector<cv::Point> star;
			for (int i = 0; i < 10; ++i) {
				const double ang = -1.5707963 + i * (3.14159265 / 5.0);
				const double rad = (i % 2 == 0) ? rOut : rIn;
				star.emplace_back(cx2 + static_cast<int>(std::cos(ang) * rad), cy2 + static_cast<int>(std::sin(ang) * rad));
			}
			if (!wireframe_) {
				std::vector<std::vector<cv::Point>> stars = { star };
				cv::fillPoly(img, stars, cv::Scalar(65, 200, 245), cv::LINE_AA);
			}
			cv::polylines(img, star, true, ink, 2, cv::LINE_AA);
			primCount += 1;

			// Archimedean spiral polyline
			const int cx3 = (w * 4) / 5;
			const int cy3 = h / 2;
			std::vector<cv::Point> spiral;
			for (int i = 0; i < 180; ++i) {
				const double t = i * 0.12;
				const double r = 2.0 + t * ((std::min)(w, h) * 0.008);
				spiral.emplace_back(cx3 + static_cast<int>(r * std::cos(t)), cy3 + static_cast<int>(r * std::sin(t)));
			}
			cv::polylines(img, spiral, false, bgrFromWx(accent_), 2, cv::LINE_AA);
			primCount += 1;
		}

		void renderMath2D(cv::Mat& img, int w, int h, bool dark, int& primCount, std::vector<CvTextOverlay>& overlays) const {
			const cv::Scalar ink = dark ? cv::Scalar(230, 236, 244) : cv::Scalar(28, 35, 48);
			const cv::Scalar grid = dark ? cv::Scalar(58, 66, 82) : cv::Scalar(210, 218, 228);
			const int padL = 54, padR = 24, padT = 36, padB = 40;
			const int pw = (std::max)(40, w - padL - padR);
			const int ph = (std::max)(40, h - padT - padB);

			for (int i = 0; i <= 8; ++i) {
				const int gx = padL + (pw * i) / 8;
				const int gy = padT + (ph * i) / 8;
				cv::line(img, { gx, padT }, { gx, padT + ph }, grid, 1);
				cv::line(img, { padL, gy }, { padL + pw, gy }, grid, 1);
			}
			cv::rectangle(img, { padL, padT }, { padL + pw, padT + ph }, ink, 1, cv::LINE_AA);

			const double xmin = -6.2831853, xmax = 6.2831853;
			const double ymin = -1.25, ymax = 1.25;
			auto mapX = [&](double x) { return padL + static_cast<int>((x - xmin) / (xmax - xmin) * pw); };
			auto mapY = [&](double y) { return padT + ph - static_cast<int>((y - ymin) / (ymax - ymin) * ph); };

			cv::line(img, { padL, mapY(0.0) }, { padL + pw, mapY(0.0) }, ink, 1, cv::LINE_AA);
			cv::line(img, { mapX(0.0), padT }, { mapX(0.0), padT + ph }, ink, 1, cv::LINE_AA);

			std::vector<cv::Point> c1, c2, c3;
			constexpr int N = 320;
			for (int i = 0; i <= N; ++i) {
				const double x = xmin + (xmax - xmin) * i / N;
				c1.emplace_back(mapX(x), mapY(std::sin(x) * std::cos(0.5 * x)));
				c2.emplace_back(mapX(x), mapY(std::exp(-0.15 * std::abs(x)) * std::sin(2.5 * x)));
				c3.emplace_back(mapX(x), mapY(0.65 * std::cos(x)));
			}
			cv::polylines(img, c1, false, cv::Scalar(245, 165, 65), 2, cv::LINE_AA);
			cv::polylines(img, c2, false, cv::Scalar(95, 210, 120), 2, cv::LINE_AA);
			cv::polylines(img, c3, false, cv::Scalar(110, 125, 245), 2, cv::LINE_AA);
			primCount += N * 3;

			overlays.push_back({ "sin(x)*cos(0.5x)", padL + 12, padT + 8, wxColour(65, 165, 245) });
			overlays.push_back({ "exp(-0.15|x|)*sin(2.5x)", padL + 180, padT + 8, wxColour(120, 210, 95) });
			overlays.push_back({ "0.65*cos(x)", padL + 410, padT + 8, wxColour(245, 125, 110) });
		}

		void renderSurface3D(cv::Mat& img, int w, int h, bool dark, bool sincMode, int& primCount, std::vector<CvTextOverlay>& overlays) const {
			const cv::Scalar edgeCol = dark ? cv::Scalar(24, 28, 36) : cv::Scalar(48, 56, 68);
			drawAxes3D(img, w, h, 2.2, dark, overlays);

			constexpr int N = 26;
			const double lo = sincMode ? -6.0 : -3.2;
			const double hi = sincMode ? 6.0 : 3.2;
			std::vector<Face3D> faces;
			faces.reserve(N * N);

			auto evalZ = [&](double x, double y) -> double {
				if (sincMode) {
					const double r = std::hypot(x, y);
					return (r < 1e-6) ? 1.5 : 1.5 * std::sin(r) / r;
				}
				return 0.85 * std::sin(x) * std::cos(y);
			};

			const double zMin = sincMode ? -0.35 : -0.85;
			const double zMax = sincMode ? 1.50 : 0.85;
			const double xyScale = 1.8 / hi;

			for (int iy = 0; iy < N; ++iy) {
				const double y0 = lo + (hi - lo) * iy / N;
				const double y1 = lo + (hi - lo) * (iy + 1) / N;
				for (int ix = 0; ix < N; ++ix) {
					const double x0 = lo + (hi - lo) * ix / N;
					const double x1 = lo + (hi - lo) * (ix + 1) / N;
					const double z00 = evalZ(x0, y0), z10 = evalZ(x1, y0), z11 = evalZ(x1, y1), z01 = evalZ(x0, y1);
					const ProjPt p00 = project3D({ x0 * xyScale, y0 * xyScale, z00 }, w, h, 0.72);
					const ProjPt p10 = project3D({ x1 * xyScale, y0 * xyScale, z10 }, w, h, 0.72);
					const ProjPt p11 = project3D({ x1 * xyScale, y1 * xyScale, z11 }, w, h, 0.72);
					const ProjPt p01 = project3D({ x0 * xyScale, y1 * xyScale, z01 }, w, h, 0.72);

					Face3D f;
					f.pts = {
						{ static_cast<int>(std::lround(p00.x)), static_cast<int>(std::lround(p00.y)) },
						{ static_cast<int>(std::lround(p10.x)), static_cast<int>(std::lround(p10.y)) },
						{ static_cast<int>(std::lround(p11.x)), static_cast<int>(std::lround(p11.y)) },
						{ static_cast<int>(std::lround(p01.x)), static_cast<int>(std::lround(p01.y)) }
					};
					f.depth = 0.25 * (p00.depth + p10.depth + p11.depth + p01.depth);
					const double avgZ = 0.25 * (z00 + z10 + z11 + z01);
					f.fill = heatColorBgr((avgZ - zMin) / (zMax - zMin));
					f.edge = edgeCol;
					faces.push_back(std::move(f));
				}
			}
			primCount += static_cast<int>(faces.size());
			renderFaces(img, faces);
		}

		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxSize sz = GetClientSize();
			if (sz.x < 32 || sz.y < 32) return;

			const auto t0 = std::chrono::steady_clock::now();
			const wxColour bg = GetBackgroundColour().IsOk() ? GetBackgroundColour() : wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
			const bool dark = ((bg.Red() * 299 + bg.Green() * 587 + bg.Blue() * 114) / 1000) < 128;
			const cv::Scalar bgBgr = dark ? cv::Scalar(34, 27, 24) : cv::Scalar(253, 251, 250);
			const cv::Scalar edgeCol = dark ? cv::Scalar(228, 234, 242) : cv::Scalar(30, 38, 50);

			cv::Mat img(sz.y, sz.x, CV_8UC3, bgBgr);
			int primCount = 0;
			std::vector<CvTextOverlay> overlays;

			if (scene_ == SceneMode::Primitives2D) {
				renderPrimitives2D(img, sz.x, sz.y, dark, primCount, overlays);
			} else if (scene_ == SceneMode::Pyramid3D) {
				drawAxes3D(img, sz.x, sz.y, 1.8, dark, overlays);
				const std::vector<Vec3> verts = {
					{ -1.0, -1.0, -0.7 }, { 1.0, -1.0, -0.7 }, { 1.0, 1.0, -0.7 }, { -1.0, 1.0, -0.7 }, { 0.0, 0.0, 1.25 }
				};
				const std::vector<std::vector<int>> idx = {
					{ 0, 1, 2, 3 }, { 0, 1, 4 }, { 1, 2, 4 }, { 2, 3, 4 }, { 3, 0, 4 }
				};
				const std::vector<cv::Scalar> cols = {
					cv::Scalar(130, 130, 145), cv::Scalar(80, 175, 245), cv::Scalar(95, 210, 135),
					cv::Scalar(240, 165, 70), cv::Scalar(210, 110, 235)
				};
				std::vector<Face3D> faces;
				appendPolyhedron(faces, verts, idx, cols, edgeCol, sz.x, sz.y, 1.0);
				primCount += static_cast<int>(faces.size());
				renderFaces(img, faces);
			} else if (scene_ == SceneMode::CubeOctahedron3D) {
				drawAxes3D(img, sz.x, sz.y, 2.2, dark, overlays);
				std::vector<Face3D> faces;
				// Cube shifted left
				const std::vector<Vec3> cVerts = {
					{ -2.1, -0.7, -0.7 }, { -0.7, -0.7, -0.7 }, { -0.7, 0.7, -0.7 }, { -2.1, 0.7, -0.7 },
					{ -2.1, -0.7,  0.7 }, { -0.7, -0.7,  0.7 }, { -0.7, 0.7,  0.7 }, { -2.1, 0.7,  0.7 }
				};
				const std::vector<std::vector<int>> cIdx = {
					{ 0, 1, 2, 3 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 },
					{ 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 0, 4, 7 }
				};
				const std::vector<cv::Scalar> cCols = {
					cv::Scalar(220, 135, 70), cv::Scalar(240, 175, 95), cv::Scalar(90, 195, 135),
					cv::Scalar(75, 165, 235), cv::Scalar(160, 115, 230), cv::Scalar(105, 210, 215)
				};
				appendPolyhedron(faces, cVerts, cIdx, cCols, edgeCol, sz.x, sz.y, 0.85);

				// Octahedron shifted right
				const std::vector<Vec3> oVerts = {
					{ 2.3, 0.0, 0.0 }, { 0.5, 0.0, 0.0 }, { 1.4, 0.9, 0.0 },
					{ 1.4, -0.9, 0.0 }, { 1.4, 0.0, 0.95 }, { 1.4, 0.0, -0.95 }
				};
				const std::vector<std::vector<int>> oIdx = {
					{ 0, 2, 4 }, { 2, 1, 4 }, { 1, 3, 4 }, { 3, 0, 4 },
					{ 0, 2, 5 }, { 2, 1, 5 }, { 1, 3, 5 }, { 3, 0, 5 }
				};
				const std::vector<cv::Scalar> oCols = {
					cv::Scalar(80, 210, 240), cv::Scalar(95, 165, 245), cv::Scalar(135, 220, 120), cv::Scalar(235, 125, 180)
				};
				appendPolyhedron(faces, oVerts, oIdx, oCols, edgeCol, sz.x, sz.y, 0.85);
				primCount += static_cast<int>(faces.size());
				renderFaces(img, faces);
			} else if (scene_ == SceneMode::TetraHelix3D) {
				drawAxes3D(img, sz.x, sz.y, 2.0, dark, overlays);
				const std::vector<Vec3> tVerts = {
					{ 0.0, 0.0, 1.1 }, { 1.0, 0.0, -0.6 }, { -0.5, 0.866, -0.6 }, { -0.5, -0.866, -0.6 }
				};
				const std::vector<std::vector<int>> tIdx = {
					{ 0, 1, 2 }, { 0, 2, 3 }, { 0, 3, 1 }, { 1, 2, 3 }
				};
				const std::vector<cv::Scalar> tCols = {
					cv::Scalar(90, 180, 245), cv::Scalar(110, 215, 130), cv::Scalar(240, 155, 85), cv::Scalar(195, 120, 235)
				};
				std::vector<Face3D> faces;
				appendPolyhedron(faces, tVerts, tIdx, tCols, edgeCol, sz.x, sz.y, 0.9);
				primCount += static_cast<int>(faces.size());
				renderFaces(img, faces);

				// Parametric 3D helix around the tetrahedron
				std::vector<cv::Point> helix;
				for (int i = 0; i <= 180; ++i) {
					const double t = -3.14159265 * 2.0 + (4.0 * 3.14159265) * i / 180.0;
					const ProjPt p = project3D({ 1.45 * std::cos(t), 1.45 * std::sin(t), t * 0.22 }, sz.x, sz.y, 0.9);
					helix.emplace_back(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)));
				}
				cv::polylines(img, helix, false, bgrFromWx(accent_), 2, cv::LINE_AA);
				primCount += 180;
			} else if (scene_ == SceneMode::Math2DGraphs) {
				renderMath2D(img, sz.x, sz.y, dark, primCount, overlays);
			} else if (scene_ == SceneMode::SurfaceSinc3D) {
				renderSurface3D(img, sz.x, sz.y, dark, true, primCount, overlays);
			} else if (scene_ == SceneMode::SurfaceWave3D) {
				renderSurface3D(img, sz.x, sz.y, dark, false, primCount, overlays);
			}

			if (canny_) {
				cv::Mat gray, edges;
				cv::cvtColor(img, gray, cv::COLOR_BGR2GRAY);
				cv::Canny(gray, edges, 55.0, 150.0);
				cv::Mat edgeBgr(sz.y, sz.x, CV_8UC3, dark ? cv::Scalar(18, 22, 28) : cv::Scalar(248, 250, 252));
				edgeBgr.setTo(cv::Scalar(80, 235, 255), edges);
				cv::addWeighted(img, 0.35, edgeBgr, 0.65, 0.0, img);
			}

			cv::Mat rgb;
			cv::cvtColor(img, rgb, cv::COLOR_BGR2RGB);
			if (!rgb.isContinuous()) rgb = rgb.clone();
			wxImage wxImg(rgb.cols, rgb.rows, rgb.data, true);
			wxBitmap bmp(wxImg);
			dc.DrawBitmap(bmp, 0, 0, false);

			for (const auto& ov : overlays) {
				dc.SetTextForeground(ov.col);
				dc.DrawText(ov.text, ov.x, ov.y);
			}

			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (onStatsUpdated) {
				onStatsUpdated(wxString::Format(
					"OpenCV %s | Canvas: %dx%d cv::Mat (CV_8UC3) | Primitives: %d | Render: %.2f ms | Drag to rotate 3D, Wheel to zoom",
					CV_VERSION, sz.x, sz.y, primCount, ms));
			}
		}

		wxColour accent_;
		SceneMode scene_ = SceneMode::Pyramid3D;
		bool wireframe_ = false;
		bool canny_ = false;
		double yawDeg_ = 36.0;
		double pitchDeg_ = 26.0;
		double zoom_ = 1.0;
		bool dragging_ = false;
		wxPoint lastMouse_;
		wxTimer animTimer_;
	};

#endif // SHOWCASE_HAS_OPENCV_PANEL_LIB

	class OpenCvGraphicsPanel : public wxPanel {
	public:
		OpenCvGraphicsPanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

#ifdef SHOWCASE_HAS_OPENCV_PANEL_LIB
			auto* bar = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* title = new wxStaticText(this, wxID_ANY, "OpenCV Graphics:");
			title->SetFont(title->GetFont().Bold());
			title->SetForegroundColour(accent_);

			sceneChoice_ = new wxChoice(this, wxID_ANY);
			sceneChoice_->Append("2D Primitives & Geometry");
			sceneChoice_->Append("3D Pyramid (Shaded)");
			sceneChoice_->Append("3D Cube & Octahedron");
			sceneChoice_->Append("3D Tetrahedron & Helix");
			sceneChoice_->Append("2D Math Graphs (OpenCV)");
			sceneChoice_->Append("3D Surface: sin(r)/r (OpenCV)");
			sceneChoice_->Append("3D Surface: sin(x)*cos(y) (OpenCV)");
			sceneChoice_->SetSelection(1);

			wireChk_ = new wxCheckBox(this, wxID_ANY, "Wireframe");
			cannyChk_ = new wxCheckBox(this, wxID_ANY, "Canny Edges");
			autoRotChk_ = new wxCheckBox(this, wxID_ANY, "Auto Rotate");
			auto* resetBtn = new wxButton(this, wxID_ANY, "Reset View");

			bar->Add(title, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			bar->Add(sceneChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
			bar->Add(wireChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			bar->Add(cannyChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			bar->Add(autoRotChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			bar->Add(resetBtn, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(bar, 0, wxEXPAND | wxALL, 6);

			canvas_ = new OpenCvCanvas(this, accent_);
			root->Add(canvas_, 1, wxEXPAND | wxLEFT | wxRIGHT, 6);

			statusLbl_ = new wxStaticText(this, wxID_ANY, "OpenCV ready.");
			statusLbl_->SetFont(mono_);
			root->Add(statusLbl_, 0, wxEXPAND | wxALL, 6);

			canvas_->onStatsUpdated = [this](const wxString& msg) {
				if (statusLbl_) statusLbl_->SetLabel(msg);
			};

			sceneChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
				canvas_->setSceneMode(static_cast<OpenCvCanvas::SceneMode>(sceneChoice_->GetSelection()));
			});
			wireChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
				canvas_->setWireframe(wireChk_->GetValue());
			});
			cannyChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
				canvas_->setCannyOverlay(cannyChk_->GetValue());
			});
			autoRotChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
				canvas_->setAutoRotate(autoRotChk_->GetValue());
			});
			resetBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				canvas_->resetView();
			});
#else
			auto* msg = new wxStaticText(this, wxID_ANY,
				"OpenCV is not enabled or <opencv2/core.hpp> / <opencv2/imgproc.hpp> were not found.");
			root->Add(msg, 0, wxALL, 12);
#endif
			SetSizer(root);
		}

	private:
		wxColour accent_;
		wxFont mono_;
#ifdef SHOWCASE_HAS_OPENCV_PANEL_LIB
		wxChoice* sceneChoice_ = nullptr;
		wxCheckBox* wireChk_ = nullptr;
		wxCheckBox* cannyChk_ = nullptr;
		wxCheckBox* autoRotChk_ = nullptr;
		OpenCvCanvas* canvas_ = nullptr;
		wxStaticText* statusLbl_ = nullptr;
#endif
	};

#ifdef SHOWCASE_HAS_TESSERACT_LIB

	struct OcrWordBox {
		int left = 0;
		int top = 0;
		int right = 0;
		int bottom = 0;
		float confidence = 0.0f;
		wxString text;
	};

	class OcrImageCanvas : public wxPanel {
	public:
		explicit OcrImageCanvas(wxWindow* parent, wxColour accent)
			: wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SUNKEN),
			  accent_(accent) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(320, 260));
			Bind(wxEVT_PAINT, &OcrImageCanvas::onPaint, this);
		}

		void setPreview(const wxImage& img, std::vector<OcrWordBox> boxes, bool showBoxes) {
			image_ = img;
			boxes_ = std::move(boxes);
			showBoxes_ = showBoxes;
			Refresh(false);
		}

		void setShowBoxes(bool show) {
			showBoxes_ = show;
			Refresh(false);
		}

	private:
		void onPaint(wxPaintEvent&) {
			wxAutoBufferedPaintDC dc(this);
			const wxSize sz = GetClientSize();
			const bool dark = wxSystemSettings::GetAppearance().IsDark();
			dc.SetBackground(wxBrush(dark ? wxColour(24, 27, 34) : wxColour(244, 246, 250)));
			dc.Clear();

			if (!image_.IsOk() || sz.x < 10 || sz.y < 10) {
				dc.SetTextForeground(dark ? wxColour(170, 178, 192) : wxColour(95, 105, 120));
				dc.DrawLabel("Browse an image or click 'Sample Image' to run OCR.",
					wxRect(12, 12, (std::max)(10, sz.x - 24), (std::max)(10, sz.y - 24)), wxALIGN_CENTER);
				return;
			}

			const int imgW = image_.GetWidth();
			const int imgH = image_.GetHeight();
			const double sx = static_cast<double>(sz.x - 16) / static_cast<double>((std::max)(1, imgW));
			const double sy = static_cast<double>(sz.y - 16) / static_cast<double>((std::max)(1, imgH));
			const double scale = (std::min)(sx, sy);
			const int drawW = (std::max)(1, static_cast<int>(std::round(imgW * scale)));
			const int drawH = (std::max)(1, static_cast<int>(std::round(imgH * scale)));
			const int offX = (sz.x - drawW) / 2;
			const int offY = (sz.y - drawH) / 2;

			wxImage scaled = image_.Scale(drawW, drawH, wxIMAGE_QUALITY_BILINEAR);
			wxBitmap bmp(scaled);
			dc.DrawBitmap(bmp, offX, offY, false);

			if (showBoxes_ && !boxes_.empty()) {
				dc.SetBrush(*wxTRANSPARENT_BRUSH);
				for (const auto& b : boxes_) {
					wxColour col = wxColour(46, 204, 113);
					if (b.confidence < 50.0f) col = wxColour(231, 76, 60);
					else if (b.confidence < 80.0f) col = wxColour(241, 196, 15);
					dc.SetPen(wxPen(col, 1));
					const int x = offX + static_cast<int>(std::round(b.left * scale));
					const int y = offY + static_cast<int>(std::round(b.top * scale));
					const int w = (std::max)(2, static_cast<int>(std::round((b.right - b.left) * scale)));
					const int h = (std::max)(2, static_cast<int>(std::round((b.bottom - b.top) * scale)));
					dc.DrawRectangle(x, y, w, h);
				}
			}
		}

		wxColour accent_;
		wxImage image_;
		std::vector<OcrWordBox> boxes_;
		bool showBoxes_ = true;
	};

	class OcrShowcasePanel : public wxPanel {
	public:
		OcrShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			wxInitAllImageHandlers();

			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* row1 = new wxWrapSizer(wxHORIZONTAL, wxWRAPSIZER_DEFAULT_FLAGS);
			auto* title = new wxStaticText(this, wxID_ANY, "Tesseract OCR:");
			title->SetFont(title->GetFont().Bold());
			title->SetForegroundColour(accent_);

			auto* browseBtn = new wxButton(this, wxID_ANY, "Browse Image...");
			auto* sampleBtn = new wxButton(this, wxID_ANY, "Sample Image");
			auto* runBtn = new wxButton(this, wxID_ANY, "Run OCR");
			auto* copyBtn = new wxButton(this, wxID_ANY, "Copy Text");

			preprocChoice_ = new wxChoice(this, wxID_ANY);
			preprocChoice_->Append("Preprocess: None (Original)");
			preprocChoice_->Append("Preprocess: Grayscale");
			preprocChoice_->Append("Preprocess: Otsu B&W");
			preprocChoice_->Append("Preprocess: Adaptive Threshold");
			preprocChoice_->Append("Preprocess: Invert Colors");
			preprocChoice_->Append("Preprocess: Upscale 2x");
			preprocChoice_->SetSelection(0);

			psmChoice_ = new wxChoice(this, wxID_ANY);
			psmChoice_->Append("PSM 3: Auto");
			psmChoice_->Append("PSM 6: Single Block");
			psmChoice_->Append("PSM 7: Single Line");
			psmChoice_->Append("PSM 8: Single Word");
			psmChoice_->Append("PSM 11: Sparse Text");
			psmChoice_->Append("PSM 4: Single Column");
			psmChoice_->SetSelection(0);

			boxesChk_ = new wxCheckBox(this, wxID_ANY, "Word Boxes");
			boxesChk_->SetValue(true);

			row1->Add(title, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			row1->Add(browseBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(sampleBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(preprocChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(psmChoice_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(boxesChk_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(runBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
			row1->Add(copyBtn, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(row1, 0, wxEXPAND | wxALL, 6);

			auto* row2 = new wxBoxSizer(wxHORIZONTAL);
			row2->Add(new wxStaticText(this, wxID_ANY, "tessdata:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			tessdataEdit_ = new wxTextCtrl(this, wxID_ANY, detectTessdataDir());
			auto* tessBrowseBtn = new wxButton(this, wxID_ANY, "...");
			tessBrowseBtn->SetMinSize(wxSize(32, -1));
			row2->Add(tessdataEdit_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			row2->Add(tessBrowseBtn, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
			row2->Add(new wxStaticText(this, wxID_ANY, "Lang:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			langEdit_ = new wxTextCtrl(this, wxID_ANY, "eng", wxDefaultPosition, wxSize(72, -1));
			row2->Add(langEdit_, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(row2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			auto* splitter = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3D);
			splitter->SetMinimumPaneSize(180);

			canvas_ = new OcrImageCanvas(splitter, accent_);
			outputText_ = new wxTextCtrl(splitter, wxID_ANY, "",
				wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
			outputText_->SetFont(mono_);

			splitter->SplitVertically(canvas_, outputText_, 460);
			splitter->SetSashGravity(0.55);
			root->Add(splitter, 1, wxEXPAND | wxLEFT | wxRIGHT, 6);

			statusLbl_ = new wxStaticText(this, wxID_ANY,
				wxString::Format("Tesseract %s ready.", tesseract::TessBaseAPI::Version()));
			statusLbl_->SetFont(mono_);
			root->Add(statusLbl_, 0, wxEXPAND | wxALL, 6);

			browseBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onBrowseImage(); });
			sampleBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onGenerateSample(); });
			runBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runOcr(); });
			copyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onCopyText(); });
			tessBrowseBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onBrowseTessdata(); });
			preprocChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { if (sourceImage_.IsOk()) runOcr(); });
			psmChoice_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { if (sourceImage_.IsOk()) runOcr(); });
			boxesChk_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
				canvas_->setShowBoxes(boxesChk_->GetValue());
			});

			SetSizer(root);
		}

	private:
		static wxString detectTessdataDir() {
			wxFileName exePath(wxStandardPaths::Get().GetExecutablePath());
			const wxString exeDir = exePath.GetPath();
			const wxString candidates[] = {
				exeDir + wxFILE_SEP_PATH + "tessdata",
				exeDir + wxFILE_SEP_PATH + ".." + wxFILE_SEP_PATH + "tessdata"
			};
			for (const auto& c : candidates) {
				if (wxDirExists(c)) return wxFileName(c).GetFullPath();
			}
			wxString envRoot;
			if (wxGetEnv("VC_TESSERACT", &envRoot) && !envRoot.empty()) {
				const wxString p = envRoot + wxFILE_SEP_PATH + "tessdata";
				if (wxDirExists(p)) return p;
			}
			wxString tessPrefix;
			if (wxGetEnv("TESSDATA_PREFIX", &tessPrefix) && wxDirExists(tessPrefix)) {
				return tessPrefix;
			}
			return exeDir + wxFILE_SEP_PATH + "tessdata";
		}

		void onBrowseTessdata() {
			wxDirDialog dlg(this, "Select tessdata Folder", tessdataEdit_->GetValue());
			if (dlg.ShowModal() == wxID_OK) {
				tessdataEdit_->SetValue(dlg.GetPath());
			}
		}

		void onBrowseImage() {
			const wxString wildcard =
				"All Supported Images (*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.webp;*.gif;*.ppm;*.pgm;*.pbm;*.ico;*.pcx;*.tga)|"
				"*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.webp;*.gif;*.ppm;*.pgm;*.pbm;*.ico;*.pcx;*.tga|"
				"PNG (*.png)|*.png|JPEG (*.jpg;*.jpeg)|*.jpg;*.jpeg|BMP (*.bmp)|*.bmp|"
				"TIFF (*.tif;*.tiff)|*.tif;*.tiff|WebP (*.webp)|*.webp|GIF (*.gif)|*.gif|All files (*.*)|*.*";
			wxFileDialog dlg(this, "Open Image for OCR", "", "", wildcard, wxFD_OPEN | wxFD_FILE_MUST_EXIST);
			if (dlg.ShowModal() != wxID_OK) return;

			const wxString path = dlg.GetPath();
			wxImage loaded;
			{
				wxLogNull noLog;
				loaded.LoadFile(path);
			}
#ifdef SHOWCASE_HAS_OPENCV_IMGCODECS
			if (!loaded.IsOk()) {
				cv::Mat mat = cv::imread(path.ToStdString(), cv::IMREAD_COLOR);
				if (!mat.empty()) {
					cv::Mat rgb;
					cv::cvtColor(mat, rgb, cv::COLOR_BGR2RGB);
					if (!rgb.isContinuous()) rgb = rgb.clone();
					loaded = wxImage(rgb.cols, rgb.rows, rgb.data, true).Copy();
				}
			}
#endif
			if (!loaded.IsOk()) {
				statusLbl_->SetLabel("Failed to load image: " + wxFileName(path).GetFullName());
				return;
			}
			sourceImage_ = loaded;
			loadedLabel_ = wxFileName(path).GetFullName();
			runOcr();
		}

		void onGenerateSample() {
			wxBitmap bmp(760, 260, 24);
			{
				wxMemoryDC dc(bmp);
				dc.SetBackground(*wxWHITE_BRUSH);
				dc.Clear();
				dc.SetTextForeground(wxColour(20, 24, 30));

				wxFont hFont(22, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
				dc.SetFont(hFont);
				dc.DrawText("wxAppCreator OCR Demo", 36, 28);

				wxFont bFont(15, wxFONTFAMILY_MODERN, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
				dc.SetFont(bFont);
				dc.DrawText("Engine: Tesseract + OpenCV Preprocessing", 36, 86);
				dc.DrawText("Invoice #2026-0842   Total: $1,495.50", 36, 130);
				dc.DrawText("The quick brown fox jumps over the lazy dog.", 36, 174);
			}
			sourceImage_ = bmp.ConvertToImage();
			loadedLabel_ = "synthetic_sample.png";
			runOcr();
		}

		void onCopyText() {
			if (wxTheClipboard && wxTheClipboard->Open()) {
				wxTheClipboard->SetData(new wxTextDataObject(outputText_->GetValue()));
				wxTheClipboard->Close();
				statusLbl_->SetLabel("Copied extracted OCR text to clipboard.");
			}
		}

		wxImage preprocessImage(const wxImage& src) const {
			if (!src.IsOk()) return src;
			wxImage rgbImg = src.Copy();
			if (rgbImg.HasAlpha()) rgbImg.ClearAlpha();
			const int mode = preprocChoice_->GetSelection();
			if (mode <= 0) return rgbImg;

#ifdef SHOWCASE_HAS_OPENCV_PANEL_LIB
			cv::Mat rgb(rgbImg.GetHeight(), rgbImg.GetWidth(), CV_8UC3, rgbImg.GetData());
			cv::Mat outRgb;
			if (mode == 1) {
				cv::Mat gray;
				cv::cvtColor(rgb, gray, cv::COLOR_RGB2GRAY);
				cv::cvtColor(gray, outRgb, cv::COLOR_GRAY2RGB);
			} else if (mode == 2) {
				cv::Mat gray, bw;
				cv::cvtColor(rgb, gray, cv::COLOR_RGB2GRAY);
				cv::threshold(gray, bw, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
				cv::cvtColor(bw, outRgb, cv::COLOR_GRAY2RGB);
			} else if (mode == 3) {
				cv::Mat gray, bw;
				cv::cvtColor(rgb, gray, cv::COLOR_RGB2GRAY);
				cv::adaptiveThreshold(gray, bw, 255, cv::ADAPTIVE_THRESH_GAUSSIAN_C, cv::THRESH_BINARY, 21, 9);
				cv::cvtColor(bw, outRgb, cv::COLOR_GRAY2RGB);
			} else if (mode == 4) {
				cv::bitwise_not(rgb, outRgb);
			} else {
				cv::resize(rgb, outRgb, cv::Size(), 2.0, 2.0, cv::INTER_CUBIC);
			}
			if (!outRgb.isContinuous()) outRgb = outRgb.clone();
			return wxImage(outRgb.cols, outRgb.rows, outRgb.data, true).Copy();
#else
			if (mode == 1 || mode == 2 || mode == 3) {
				return rgbImg.ConvertToGreyscale();
			} else if (mode == 5) {
				return rgbImg.Scale(rgbImg.GetWidth() * 2, rgbImg.GetHeight() * 2, wxIMAGE_QUALITY_BICUBIC);
			}
			return rgbImg;
#endif
		}

		tesseract::PageSegMode selectedPsm() const {
			switch (psmChoice_->GetSelection()) {
				case 1: return tesseract::PSM_SINGLE_BLOCK;
				case 2: return tesseract::PSM_SINGLE_LINE;
				case 3: return tesseract::PSM_SINGLE_WORD;
				case 4: return tesseract::PSM_SPARSE_TEXT;
				case 5: return tesseract::PSM_SINGLE_COLUMN;
				default: return tesseract::PSM_AUTO;
			}
		}

		void runOcr() {
			if (!sourceImage_.IsOk()) {
				statusLbl_->SetLabel("Load an image or click 'Sample Image' first.");
				return;
			}

			const auto t0 = std::chrono::steady_clock::now();
			wxImage proc = preprocessImage(sourceImage_);
			if (!proc.IsOk()) return;

			const wxString tessDir = tessdataEdit_->GetValue().Trim(true).Trim(false);
			wxString lang = langEdit_->GetValue().Trim(true).Trim(false);
			if (lang.empty()) lang = "eng";

			tesseract::TessBaseAPI api;
			const wxScopedCharBuffer tessDirUtf8 = tessDir.utf8_str();
			const wxScopedCharBuffer langUtf8 = lang.utf8_str();
			const char* dataPath = tessDir.empty() ? nullptr : tessDirUtf8.data();
			if (api.Init(dataPath, langUtf8.data()) != 0) {
				canvas_->setPreview(proc, {}, boxesChk_->GetValue());
				outputText_->SetValue("");
				statusLbl_->SetLabel("Tesseract Init failed. Check tessdata folder & '" + lang + ".traineddata'.");
				return;
			}

			if (!proc.GetData() || proc.GetWidth() <= 0 || proc.GetHeight() <= 0) {
				api.End();
				statusLbl_->SetLabel("Invalid image buffer for OCR.");
				return;
			}

			api.SetPageSegMode(selectedPsm());
			api.SetImage(proc.GetData(), proc.GetWidth(), proc.GetHeight(), 3, proc.GetWidth() * 3);
			api.SetSourceResolution(96);
			if (api.Recognize(nullptr) != 0) {
				api.End();
				statusLbl_->SetLabel("Tesseract Recognize failed.");
				return;
			}

			char* rawText = api.GetUTF8Text();
			wxString extracted = rawText ? wxString::FromUTF8(rawText) : wxString();
			delete[] rawText;

			std::vector<OcrWordBox> boxes;
			if (tesseract::ResultIterator* ri = api.GetIterator()) {
				do {
					const char* word = ri->GetUTF8Text(tesseract::RIL_WORD);
					if (word) {
						OcrWordBox wb;
						wb.text = wxString::FromUTF8(word);
						wb.confidence = ri->Confidence(tesseract::RIL_WORD);
						ri->BoundingBox(tesseract::RIL_WORD, &wb.left, &wb.top, &wb.right, &wb.bottom);
						boxes.push_back(std::move(wb));
						delete[] word;
					}
				} while (ri->Next(tesseract::RIL_WORD));
				delete ri;
			}

			const int meanConf = api.MeanTextConf();
			api.End();

			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			outputText_->SetValue(extracted);
			canvas_->setPreview(proc, boxes, boxesChk_->GetValue());
			statusLbl_->SetLabel(wxString::Format(
				"Tesseract %s | %s (%dx%d) | Words: %zu | Mean Conf: %d%% | Time: %.1f ms",
				tesseract::TessBaseAPI::Version(), loadedLabel_, proc.GetWidth(), proc.GetHeight(),
				boxes.size(), meanConf, ms));
		}

		wxColour accent_;
		wxFont mono_;
		wxChoice* preprocChoice_ = nullptr;
		wxChoice* psmChoice_ = nullptr;
		wxCheckBox* boxesChk_ = nullptr;
		wxTextCtrl* tessdataEdit_ = nullptr;
		wxTextCtrl* langEdit_ = nullptr;
		OcrImageCanvas* canvas_ = nullptr;
		wxTextCtrl* outputText_ = nullptr;
		wxStaticText* statusLbl_ = nullptr;
		wxImage sourceImage_;
		wxString loadedLabel_;
	};

#endif // SHOWCASE_HAS_TESSERACT_LIB

	class OpenCvShowcasePanel : public wxPanel {
	public:
		OpenCvShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY) {
			auto* root = new wxBoxSizer(wxVERTICAL);

#if defined(SHOWCASE_HAS_OPENCV_PANEL_LIB) && defined(SHOWCASE_HAS_TESSERACT_LIB)
			auto* subBook = new wxNotebook(this, wxID_ANY);
			subBook->AddPage(new OpenCvGraphicsPanel(subBook, accent, monoFont), "2D / 3D / Math Graphics");
			subBook->AddPage(new OcrShowcasePanel(subBook, accent, monoFont), "OCR (Tesseract + OpenCV)");
			root->Add(subBook, 1, wxEXPAND);
#elif defined(SHOWCASE_HAS_OPENCV_PANEL_LIB)
			root->Add(new OpenCvGraphicsPanel(this, accent, monoFont), 1, wxEXPAND);
#elif defined(SHOWCASE_HAS_TESSERACT_LIB)
			root->Add(new OcrShowcasePanel(this, accent, monoFont), 1, wxEXPAND);
#else
			auto* msg = new wxStaticText(this, wxID_ANY,
				"Neither OpenCV nor Tesseract headers were found. Check VC_OPENCV / VC_TESSERACT.");
			root->Add(msg, 0, wxALL, 12);
#endif
			SetSizer(root);
		}
	};

} // namespace ModuleShowcase::OpenCvUI
