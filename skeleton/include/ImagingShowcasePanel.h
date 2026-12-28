#pragma once

// Showcase panel for Raster Codecs, Resize & Font Rendering:
//   libpng, libjpeg-turbo, stb (stb_image/stb_image_write/stb_image_resize2), FreeType.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <wx/button.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/graphics.h>
#include <wx/image.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/slider.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#if defined(APP_WITH_LIBPNG) && __has_include(<png.h>)
#include <png.h>
#define SHOWCASE_HAS_LIBPNG 1
#elif defined(APP_WITH_LIBPNG) && __has_include(<libpng16/png.h>)
#include <libpng16/png.h>
#define SHOWCASE_HAS_LIBPNG 1
#endif

#if defined(APP_WITH_LIBJPEG) && __has_include(<jpeglib.h>)
#include <jpeglib.h>
#include <setjmp.h>
#define SHOWCASE_HAS_LIBJPEG 1
#endif

#if defined(APP_WITH_STB) && __has_include(<stb_image.h>) && __has_include(<stb_image_write.h>)
#ifndef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#endif
#ifndef STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#endif
#include <stb_image.h>
#include <stb_image_write.h>
#if __has_include(<stb_image_resize2.h>)
#ifndef STB_IMAGE_RESIZE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#endif
#include <stb_image_resize2.h>
#define SHOWCASE_HAS_STBIR2 1
#endif
#define SHOWCASE_HAS_STB 1
#endif

#if defined(APP_WITH_FREETYPE) && __has_include(<ft2build.h>)
#include <ft2build.h>
#include FT_FREETYPE_H
#define SHOWCASE_HAS_FREETYPE 1
#endif

namespace ModuleShowcase::ImagingUI {

	class ImagePreviewCanvas : public wxPanel {
	public:
		ImagePreviewCanvas(wxWindow* parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE) {
			SetBackgroundStyle(wxBG_STYLE_PAINT);
			SetMinSize(wxSize(FromDIP(240), FromDIP(180)));
			Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
				wxAutoBufferedPaintDC dc(this);
				dc.SetBackground(wxBrush(wxColour(24, 28, 36)));
				dc.Clear();
				const wxSize sz = GetClientSize();
				if (rgb_.empty() || w_ <= 0 || h_ <= 0) {
					dc.SetTextForeground(wxColour(180, 190, 205));
					dc.DrawText("Click 'Generate / Run Codecs' or 'Rasterize FreeType' to preview", 10, 10);
					return;
				}
				wxImage img(w_, h_, const_cast<unsigned char*>(rgb_.data()), true);
				if (!img.IsOk()) return;
				const double sc = (std::min)(static_cast<double>(sz.x - 16) / w_, static_cast<double>(sz.y - 16) / h_);
				const int dw = (std::max)(1, static_cast<int>(w_ * sc));
				const int dh = (std::max)(1, static_cast<int>(h_ * sc));
				wxBitmap bmp(img.Scale(dw, dh, wxIMAGE_QUALITY_BILINEAR));
				dc.DrawBitmap(bmp, (sz.x - dw) / 2, (sz.y - dh) / 2, false);
			});
		}

		void setRGB(int w, int h, std::vector<unsigned char> rgb) {
			w_ = w;
			h_ = h;
			rgb_ = std::move(rgb);
			Refresh(false);
		}

	private:
		int w_ = 0, h_ = 0;
		std::vector<unsigned char> rgb_;
	};

	class ImagingShowcasePanel : public wxPanel {
	public:
		ImagingShowcasePanel(wxWindow* parent, wxColour accent, const wxFont& monoFont)
			: wxPanel(parent, wxID_ANY), accent_(accent), mono_(monoFont) {
			auto* root = new wxBoxSizer(wxVERTICAL);

			auto* hdr = new wxStaticText(this, wxID_ANY,
				"Imaging & Typography Suite (libpng + libjpeg-turbo + stb + FreeType)");
			hdr->SetFont(hdr->GetFont().Bold());
			hdr->SetForegroundColour(accent_);
			root->Add(hdr, 0, wxLEFT | wxRIGHT | wxTOP, 8);

			auto* r1 = new wxBoxSizer(wxHORIZONTAL);
			auto* runCodecBtn = new wxButton(this, wxID_ANY, "Generate & Run PNG/JPG/STB");
			auto* openImgBtn = new wxButton(this, wxID_ANY, "Open Image (stb)...");
			jpegQ_ = new wxSlider(this, wxID_ANY, 85, 10, 100, wxDefaultPosition, wxSize(FromDIP(110), -1), wxSL_HORIZONTAL | wxSL_VALUE_LABEL);
			r1->Add(runCodecBtn, 0, wxRIGHT, 6);
			r1->Add(openImgBtn, 0, wxRIGHT, 10);
			r1->Add(new wxStaticText(this, wxID_ANY, "JPEG Quality:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r1->Add(jpegQ_, 0, wxALIGN_CENTER_VERTICAL);
			root->Add(r1, 0, wxEXPAND | wxALL, 6);

			auto* r2 = new wxBoxSizer(wxHORIZONTAL);
			ftTextIn_ = new wxTextCtrl(this, wxID_ANY, "FreeType 2.13 + wxAppCreator", wxDefaultPosition, wxSize(FromDIP(210), -1));
			ftPxSlider_ = new wxSlider(this, wxID_ANY, 38, 14, 72, wxDefaultPosition, wxSize(FromDIP(110), -1), wxSL_HORIZONTAL | wxSL_VALUE_LABEL);
			auto* ftBtn = new wxButton(this, wxID_ANY, "Rasterize FreeType Text");
			auto* ftFontBtn = new wxButton(this, wxID_ANY, "Pick .ttf Font...");
			r2->Add(new wxStaticText(this, wxID_ANY, "Text:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r2->Add(ftTextIn_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r2->Add(new wxStaticText(this, wxID_ANY, "px:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
			r2->Add(ftPxSlider_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
			r2->Add(ftBtn, 0, wxRIGHT, 4);
			r2->Add(ftFontBtn, 0);
			root->Add(r2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

			auto* splitRow = new wxBoxSizer(wxHORIZONTAL);
			preview_ = new ImagePreviewCanvas(this);
			out_ = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
			out_->SetFont(mono_);
			splitRow->Add(preview_, 1, wxEXPAND | wxRIGHT, 6);
			splitRow->Add(out_, 1, wxEXPAND);
			root->Add(splitRow, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
			SetSizer(root);

			runCodecBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runCodecBench(); });
			openImgBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { openWithStb(); });
			ftBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { runFreeTypeRender(); });
			ftFontBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
				wxFileDialog dlg(this, "Choose TrueType/OpenType Font", "", "", "Fonts (*.ttf;*.otf)|*.ttf;*.otf", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
				if (dlg.ShowModal() == wxID_OK) {
					customFontPath_ = std::string(dlg.GetPath().utf8_string());
					runFreeTypeRender();
				}
			});
		}

	private:
		void makeProceduralImage(int w, int h, std::vector<unsigned char>& rgb) {
			rgb.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 3u);
			for (int y = 0; y < h; ++y) {
				for (int x = 0; x < w; ++x) {
					const double fx = static_cast<double>(x) / w;
					const double fy = static_cast<double>(y) / h;
					const double wave = 0.5 + 0.5 * std::sin(fx * 18.0 + std::cos(fy * 10.0) * 2.0);
					unsigned char r = static_cast<unsigned char>(255.0 * (0.2 + 0.75 * fx));
					unsigned char g = static_cast<unsigned char>(255.0 * wave * 0.85);
					unsigned char b = static_cast<unsigned char>(255.0 * (1.0 - 0.7 * fy));
					if ((x % 40 == 0) || (y % 40 == 0)) { r = 235; g = 240; b = 248; }
					const size_t idx = (static_cast<size_t>(y) * w + x) * 3u;
					rgb[idx + 0] = r;
					rgb[idx + 1] = g;
					rgb[idx + 2] = b;
				}
			}
		}

		void runCodecBench() {
			const int W = 384, H = 240;
			std::vector<unsigned char> rgb;
			makeProceduralImage(W, H, rgb);
			std::ostringstream ss;
			ss << "[Image Codec Roundtrip] Procedural RGB24: " << W << "x" << H
			   << " (" << rgb.size() << " B raw)\n\n";

#ifdef SHOWCASE_HAS_LIBPNG
			{
				std::vector<unsigned char> pngBuf;
				png_structp pngPtr = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
				png_infop infoPtr = pngPtr ? png_create_info_struct(pngPtr) : nullptr;
				if (pngPtr && infoPtr && setjmp(png_jmpbuf(pngPtr)) == 0) {
					png_set_write_fn(pngPtr, &pngBuf,
						[](png_structp ps, png_bytep data, png_size_t len) {
							auto* v = static_cast<std::vector<unsigned char>*>(png_get_io_ptr(ps));
							v->insert(v->end(), data, data + len);
						},
						[](png_structp) {});
					png_set_IHDR(pngPtr, infoPtr, W, H, 8, PNG_COLOR_TYPE_RGB,
						PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
					png_write_info(pngPtr, infoPtr);
					std::vector<png_bytep> rows(H);
					for (int y = 0; y < H; ++y) rows[y] = rgb.data() + static_cast<size_t>(y) * W * 3u;
					png_write_image(pngPtr, rows.data());
					png_write_end(pngPtr, nullptr);
					ss << "  - libpng (" << PNG_LIBPNG_VER_STRING << "): encoded " << pngBuf.size() << " B ("
					   << std::fixed << std::setprecision(1) << (100.0 * pngBuf.size() / rgb.size()) << "% of raw)\n";
				}
				if (pngPtr) png_destroy_write_struct(&pngPtr, infoPtr ? &infoPtr : nullptr);
			}
#else
			ss << "  - libpng: not enabled/found (VC_LIBPNG)\n";
#endif

#ifdef SHOWCASE_HAS_LIBJPEG
			{
				struct JpgErr { jpeg_error_mgr pub; jmp_buf env; };
				JpgErr jerr{};
				jpeg_compress_struct cinfo{};
				cinfo.err = jpeg_std_error(&jerr.pub);
				jerr.pub.error_exit = [](j_common_ptr ci) {
					auto* je = reinterpret_cast<JpgErr*>(ci->err);
					longjmp(je->env, 1);
				};
				unsigned char* jpgMem = nullptr;
				unsigned long jpgSize = 0;
				const int qual = jpegQ_->GetValue();
				if (setjmp(jerr.env) == 0) {
					jpeg_create_compress(&cinfo);
					jpeg_mem_dest(&cinfo, &jpgMem, &jpgSize);
					cinfo.image_width = W;
					cinfo.image_height = H;
					cinfo.input_components = 3;
					cinfo.in_color_space = JCS_RGB;
					jpeg_set_defaults(&cinfo);
					jpeg_set_quality(&cinfo, qual, TRUE);
					jpeg_start_compress(&cinfo, TRUE);
					while (cinfo.next_scanline < cinfo.image_height) {
						JSAMPROW rp[1] = { rgb.data() + static_cast<size_t>(cinfo.next_scanline) * W * 3u };
						jpeg_write_scanlines(&cinfo, rp, 1);
					}
					jpeg_finish_compress(&cinfo);
					jpeg_destroy_compress(&cinfo);

					// Decode back to preview lossy JPEG artifacts interactively
					jpeg_decompress_struct dinfo{};
					dinfo.err = jpeg_std_error(&jerr.pub);
					if (setjmp(jerr.env) == 0) {
						jpeg_create_decompress(&dinfo);
						jpeg_mem_src(&dinfo, jpgMem, jpgSize);
						jpeg_read_header(&dinfo, TRUE);
						dinfo.out_color_space = JCS_RGB;
						jpeg_start_decompress(&dinfo);
						std::vector<unsigned char> decoded(static_cast<size_t>(dinfo.output_width) * dinfo.output_height * 3u);
						while (dinfo.output_scanline < dinfo.output_height) {
							JSAMPROW rp[1] = { decoded.data() + static_cast<size_t>(dinfo.output_scanline) * dinfo.output_width * 3u };
							jpeg_read_scanlines(&dinfo, rp, 1);
						}
						jpeg_finish_decompress(&dinfo);
						jpeg_destroy_decompress(&dinfo);
						rgb = std::move(decoded);
					}
					ss << "  - libjpeg-turbo (Q=" << qual << "): encoded " << jpgSize << " B ("
					   << std::fixed << std::setprecision(1) << (100.0 * jpgSize / (static_cast<double>(W) * H * 3.0))
					   << "% of raw), decoded back OK\n";
				}
				if (jpgMem) free(jpgMem);
			}
#else
			ss << "  - libjpeg-turbo: not enabled/found (VC_LIBJPEG)\n";
#endif

#ifdef SHOWCASE_HAS_STB
			{
				std::vector<unsigned char> tgaBuf;
				stbi_write_tga_to_func(
					[](void* ctx, void* data, int size) {
						auto* v = static_cast<std::vector<unsigned char>*>(ctx);
						const auto* b = static_cast<const unsigned char*>(data);
						v->insert(v->end(), b, b + size);
					},
					&tgaBuf, W, H, 3, rgb.data());
				ss << "  - stb_image_write (TGA): encoded " << tgaBuf.size() << " B\n";
#ifdef SHOWCASE_HAS_STBIR2
				std::vector<unsigned char> smallRgb(static_cast<size_t>(W / 2) * (H / 2) * 3u);
				stbir_resize_uint8_linear(rgb.data(), W, H, 0, smallRgb.data(), W / 2, H / 2, 0, STBIR_RGB);
				ss << "  - stb_image_resize2: resized " << W << "x" << H << " -> " << (W / 2) << "x" << (H / 2) << " OK\n";
#endif
			}
#else
			ss << "  - stb: not enabled/found (VC_STB)\n";
#endif

			preview_->setRGB(W, H, std::move(rgb));
			out_->SetValue(wxString::FromUTF8(ss.str()));
		}

		void openWithStb() {
#ifdef SHOWCASE_HAS_STB
			wxFileDialog dlg(this, "Open Image with stb_image", "", "",
				"Images (*.png;*.jpg;*.jpeg;*.bmp;*.tga)|*.png;*.jpg;*.jpeg;*.bmp;*.tga", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
			if (dlg.ShowModal() != wxID_OK) return;
			int w = 0, h = 0, comp = 0;
			unsigned char* px = stbi_load(std::string(dlg.GetPath().utf8_string()).c_str(), &w, &h, &comp, 3);
			if (!px || w <= 0 || h <= 0) {
				out_->SetValue(wxString::Format("stb_image failed: %s", stbi_failure_reason() ? stbi_failure_reason() : "unknown"));
				if (px) stbi_image_free(px);
				return;
			}
			std::vector<unsigned char> rgb(px, px + static_cast<size_t>(w) * h * 3u);
			stbi_image_free(px);
			preview_->setRGB(w, h, std::move(rgb));
			out_->SetValue(wxString::Format("Loaded via stb_image: %dx%d (%d channels)", w, h, comp));
#else
			out_->SetValue("stb headers not enabled/found (VC_STB).");
#endif
		}

		void runFreeTypeRender() {
#ifdef SHOWCASE_HAS_FREETYPE
			FT_Library lib = nullptr;
			if (FT_Init_FreeType(&lib) != 0) {
				out_->SetValue("FT_Init_FreeType failed.");
				return;
			}
			std::vector<std::string> candidates;
			if (!customFontPath_.empty()) candidates.push_back(customFontPath_);
			candidates.push_back("C:\\Windows\\Fonts\\arial.ttf");
			candidates.push_back("C:\\Windows\\Fonts\\segoeui.ttf");
			candidates.push_back("C:\\Windows\\Fonts\\consola.ttf");
			candidates.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");

			FT_Face face = nullptr;
			std::string usedFont;
			for (const auto& p : candidates) {
				if (std::filesystem::exists(p) && FT_New_Face(lib, p.c_str(), 0, &face) == 0) {
					usedFont = p;
					break;
				}
			}
			if (!face) {
				out_->SetValue("No .ttf font found automatically. Click 'Pick .ttf Font...' to select one.");
				FT_Done_FreeType(lib);
				return;
			}

			const int pxSz = ftPxSlider_->GetValue();
			FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pxSz));
			const std::string text = std::string(ftTextIn_->GetValue().utf8_string());

			const int W = 520, H = 160;
			std::vector<unsigned char> canvas(static_cast<size_t>(W) * H * 3u, 22);
			int penX = 16;
			const int baseline = H / 2 + pxSz / 3;
			std::ostringstream ss;
			ss << "[FreeType Rasterizer]\n"
			   << "  Font: " << usedFont << " (" << pxSz << " px)\n";

			int rendered = 0;
			for (unsigned char ch : text) {
				if (FT_Load_Char(face, ch, FT_LOAD_RENDER) != 0) continue;
				const FT_GlyphSlot g = face->glyph;
				const FT_Bitmap& bm = g->bitmap;
				for (unsigned int row = 0; row < bm.rows; ++row) {
					for (unsigned int col = 0; col < bm.width; ++col) {
						const int dx = penX + g->bitmap_left + static_cast<int>(col);
						const int dy = baseline - g->bitmap_top + static_cast<int>(row);
						if (dx < 0 || dx >= W || dy < 0 || dy >= H) continue;
						const unsigned char a = bm.buffer[row * static_cast<unsigned int>(bm.pitch) + col];
						const size_t idx = (static_cast<size_t>(dy) * W + dx) * 3u;
						canvas[idx + 0] = static_cast<unsigned char>(std::min<int>(255, canvas[idx + 0] + (a * 110) / 255));
						canvas[idx + 1] = static_cast<unsigned char>(std::min<int>(255, canvas[idx + 1] + (a * 215) / 255));
						canvas[idx + 2] = static_cast<unsigned char>(std::min<int>(255, canvas[idx + 2] + a));
					}
				}
				penX += static_cast<int>(g->advance.x >> 6);
				++rendered;
			}
			ss << "  Rasterized " << rendered << " glyphs, final penX = " << penX << " px\n";

			FT_Done_Face(face);
			FT_Done_FreeType(lib);
			preview_->setRGB(W, H, std::move(canvas));
			out_->SetValue(wxString::FromUTF8(ss.str()));
#else
			out_->SetValue("FreeType headers not enabled/found (VC_FREETYPE).");
#endif
		}

		wxColour accent_;
		wxFont mono_;
		std::string customFontPath_;
		wxSlider* jpegQ_ = nullptr;
		wxTextCtrl* ftTextIn_ = nullptr;
		wxSlider* ftPxSlider_ = nullptr;
		ImagePreviewCanvas* preview_ = nullptr;
		wxTextCtrl* out_ = nullptr;
	};

} // namespace ModuleShowcase::ImagingUI
