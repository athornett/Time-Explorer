// lro_film.hpp - LRO Film Maker for C++ programs, V1.0 BETA 251226
// Author: Andrew Thornett, Lichfield Radio Observatory (LRO), UK - www.astronomy.me.uk - contact@astronomy.me.uk
// Licence: GNU AGPL-3.0. Amateur-produced: no guarantees, no liability for damage, use at your own risk.
//
// Gives a Windows program a narrated film: a tour of the program, the results of its data, or both, in a choice of lengths,
// with two synthesised voices (a woman and a man) that take turns. Same look, words and rules as lro_film.py, the edition for Python.
// Needs nothing but Windows 10 or 11: GDI+ draws, Windows' own voices speak, Media Foundation writes the .mp4 (H.264 and AAC).
//
//   #include "lro_film.hpp"
//   lrofilm::Pack p;  p.name = "My program"; p.version = "V1.1 BETA 251226"; p.tour = []{ return std::vector<lrofilm::Scene>{...}; }; p.results = ...
//   lrofilm::ask(window, p);                   // the window "Make a film" (the program stays usable)
//   if (lrofilm::command(lrofilm::arguments(), p, &code)) return code;     // for command-line programs: --film [tour|results|both] [--minutes 2|5|10|15|all] ...
//
// All texts are UTF-8. A scene has lines of depth 1 (always wanted), 2 and 3 (only in longer films); the chosen length decides which are used.
#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#endif
#include "lro_film_voice.h"

namespace lrofilm {
static const char* const FILM_VERSION = "V1.0 251226";
static const int FPS = 25;
static const double W0 = 1920, H0 = 1080, BX = 40, BY = 116, BW = 1840, BH = 796;      // a picture of 1920 x 1080 units; the picture area
static const double PAUSE_SCENE = 1.25, PAUSE_TURN = .55, PAUSE_LINE = .30, LEAD = 1.8, TAIL = 3.2;
struct Col { int r, g, b; };
static const Col BG{8, 22, 51}, PANEL{16, 38, 82}, INK{232, 236, 246}, ACC{255, 207, 90}, DIM{150, 170, 205}, GRID{39, 64, 111}, EDGE{109, 132, 181};
static const Col COLS[6] = {{127, 208, 255}, {255, 207, 90}, {123, 224, 160}, {255, 138, 92}, {192, 139, 255}, {255, 127, 174}};
struct NoData : std::runtime_error { using std::runtime_error::runtime_error; };          // thrown by a results function when there is nothing to talk about
struct Stopped : std::runtime_error { Stopped() : std::runtime_error("stopped") {} };

// ------------------------------------------------------------------------------------------------ words and numbers
inline std::wstring wide(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n); return w; }
inline std::string utf8(const std::wstring& w) { if (w.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
inline std::string fmt(const char* f, double v) { char b[80]; std::snprintf(b, sizeof b, f, v); return b; }
inline void swap_all(std::string& s, const std::string& a, const std::string& b) { for (size_t k = 0; (k = s.find(a, k)) != std::string::npos; k += b.size()) s.replace(k, a.size(), b); }
// a number as it should be read: 11063 -> 11,100; 0.0423 -> 0.0423; 5.00 -> 5
inline std::string num(double x, int sig = 3) {
    if (!std::isfinite(x)) return "unknown";
    if (x == 0) return "0";
    int e = int(std::floor(std::log10(std::fabs(x)))), d = sig - 1 - e; double p = std::pow(10., d), y = d > 300 ? x : std::round(x * p) / p;
    if (std::fabs(y) >= 1e15 || std::fabs(y) < 1e-5) {
        double m = x / std::pow(10., e); std::string a = fmt("%.0f", 0); char b[40]; std::snprintf(b, sizeof b, "%.*f", sig - 1, m);
        if (std::fabs(std::atof(b)) >= 10) { m /= 10; ++e; std::snprintf(b, sizeof b, "%.*f", sig - 1, m); }
        a = b; if (a.find('.') != std::string::npos) { while (a.back() == '0') a.pop_back(); if (a.back() == '.') a.pop_back(); }
        swap_all(a, "-", "\xE2\x88\x92"); return a + " times 10 to the " + (e < 0 ? "minus " : "") + std::to_string(std::abs(e));
    }
    char b[80]; std::snprintf(b, sizeof b, "%.*f", std::max(0, d), std::fabs(y)); std::string s = b, f; size_t dot = s.find('.');
    if (dot != std::string::npos) { f = s.substr(dot); s.resize(dot); while (f.back() == '0') f.pop_back(); if (f == ".") f.clear(); }
    for (int k = int(s.size()) - 3; k > 0; k -= 3) s.insert(size_t(k), ",");
    return (y < 0 ? "\xE2\x88\x92" : "") + s + f;
}
inline std::string count(double n, const std::string& one, const std::string& many = "") { n = std::round(n); char b[40]; std::snprintf(b, sizeof b, "%.0f", n); std::string s = b; for (int k = int(s.size()) - 3; k > 0; k -= 3) s.insert(size_t(k), ","); return s + " " + (n == 1 ? one : many.empty() ? one + "s" : many); }
inline std::string span(double s) {                                                         // a length of time in words
    static const struct { double lim, q; const char* w; } L[] = {{90, 1, "second"}, {5400, 60, "minute"}, {172800, 3600, "hour"}, {86400. * 700, 86400, "day"}, {1e300, 86400 * 365.25, "year"}};
    s = std::fabs(s); for (auto& l : L) if (s < l.lim) { std::string n = num(s / l.q, 2); return n + " " + l.w + (n == "1" ? "" : "s"); } return "";
}
inline double ease(double x) { x = std::min(std::max(x, 0.), 1.); return x * x * (3 - 2 * x); }
inline std::vector<std::string> split(const std::string& s, char c) { std::vector<std::string> o(1); for (char q : s) { if (q == c) o.emplace_back(); else o.back() += q; } return o; }
inline std::vector<std::string> sentences(const std::string& t) {                           // cut after . ? ! when a capital, a number or a quotation mark follows
    std::vector<std::string> o; size_t a = 0;
    for (size_t i = 0; i + 1 < t.size(); ++i) if ((t[i] == '.' || t[i] == '?' || t[i] == '!') && t[i + 1] == ' ') {
        size_t j = i + 1; while (j < t.size() && t[j] == ' ') ++j;
        if (j < t.size() && (std::isupper((unsigned char)t[j]) || std::isdigit((unsigned char)t[j]) || t[j] == '"' || t[j] == '(' || t[j] == '\'' || (unsigned char)t[j] == 0xE2)) { o.push_back(t.substr(a, i + 1 - a)); a = j; i = j - 1; }
    }
    if (a < t.size()) o.push_back(t.substr(a)); return o;
}
inline int nwords(const std::string& t) { int n = 0; bool in = false; for (char c : t) { bool w = c != ' '; if (w && !in) ++n; in = w; } return n; }
inline double seconds(const std::string& t) {                                               // how long the words take, before they are spoken (units are written out when spoken)
    double n = 0; for (auto& w : split(t, ' ')) if (!w.empty()) {
        n += 1; int up = 0; for (unsigned char c : w) { if ((c & 0xC0) != 0x80) n += 1; if (std::isdigit(c)) n += 3.6; if (std::isupper(c)) ++up; }
        static const std::set<std::string> U = {"MHz", "GHz", "kHz", "Hz", "km", "km/s", "K", "dB", "kpc", "ms", "mm", "cm", "nm", "hPa"}; std::string v = w; while (!v.empty() && std::strchr(".,;:)", v.back())) v.pop_back(); if (U.count(v)) n += 8; else if (up > 1) n += up;
    }
    return .32 * double(sentences(t).size()) + n / 14.6;
}

// ------------------------------------------------------------------------------------------------ drawing: 1840 x 796 units, whatever the size of the film
struct Gdi { ULONG_PTR t = 0; Gdi() { Gdiplus::GdiplusStartupInput i; Gdiplus::GdiplusStartup(&t, &i, nullptr); } ~Gdi() {} };
inline void need_gdi() { static Gdi g; }
typedef std::pair<double, double> Pt;
class Canvas {
public:
    std::unique_ptr<Gdiplus::Bitmap> bm; std::unique_ptr<Gdiplus::Graphics> g; double k, w, h;
    Canvas(double k_, double w_ = BW, double h_ = BH, Col bg = BG, const Canvas* base = nullptr) : k(k_), w(w_), h(h_) {
        need_gdi(); int W = std::max(1, int(std::lround(w * k))), H = std::max(1, int(std::lround(h * k))); bm.reset(new Gdiplus::Bitmap(W, H, PixelFormat32bppPARGB)); g.reset(new Gdiplus::Graphics(bm.get()));
        g->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias); g->SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias); g->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf); g->SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        if (base) { g->SetCompositingMode(Gdiplus::CompositingModeSourceCopy); g->DrawImage(base->bm.get(), Gdiplus::Rect(0, 0, W, H), 0, 0, W, H, Gdiplus::UnitPixel); g->SetCompositingMode(Gdiplus::CompositingModeSourceOver); } else g->Clear(gc(bg));
    }
    static Gdiplus::Color gc(Col c, double a = 255) { return Gdiplus::Color(BYTE(std::min(255., std::max(0., a))), BYTE(c.r), BYTE(c.g), BYTE(c.b)); }
    float f(double v) const { return float(v * k); }
    std::vector<Gdiplus::PointF> pts(const std::vector<Pt>& p) const { std::vector<Gdiplus::PointF> o; for (auto& q : p) o.emplace_back(f(q.first), f(q.second)); return o; }
    void line(const std::vector<Pt>& p, Col c = INK, double wd = 3, double a = 255, bool dash = false) { if (p.size() < 2) return; Gdiplus::Pen q(gc(c, a), std::max(1.f, f(wd))); q.SetLineJoin(Gdiplus::LineJoinRound); if (dash) q.SetDashStyle(Gdiplus::DashStyleDash); auto v = pts(p); g->DrawLines(&q, v.data(), int(v.size())); }
    void line(double x0, double y0, double x1, double y1, Col c = INK, double wd = 3, double a = 255) { line({{x0, y0}, {x1, y1}}, c, wd, a); }
    void poly(const std::vector<Pt>& p, Col c, double a = 255) { if (p.size() < 3) return; Gdiplus::SolidBrush b(gc(c, a)); auto v = pts(p); g->FillPolygon(&b, v.data(), int(v.size())); }
    void ellipse(double x, double y, double rx, double ry, Col c, double a = 255) { Gdiplus::SolidBrush b(gc(c, a)); g->FillEllipse(&b, f(x - rx), f(y - ry), f(2 * rx), f(2 * ry)); }
    void circle(double x, double y, double r, Col c, double a = 255) { ellipse(x, y, r, r, c, a); }
    void ring(double x, double y, double rx, double ry, Col c, double wd = 3, double a = 255) { Gdiplus::Pen q(gc(c, a), std::max(1.f, f(wd))); g->DrawEllipse(&q, f(x - rx), f(y - ry), f(2 * rx), f(2 * ry)); }
    void arc(double x, double y, double r, double a0, double sweep, Col c, double wd = 3) { Gdiplus::Pen q(gc(c), std::max(1.f, f(wd))); g->DrawArc(&q, f(x - r), f(y - r), f(2 * r), f(2 * r), float(a0), float(sweep)); }
    void glow(double x, double y, double r, Col c, double a = 60) { for (int q = 6; q; --q) circle(x, y, r * q / 6., c, a / 6. + a * (6 - q) / 14.); }
    void rect(double x0, double y0, double x1, double y1, Col c, double a = 255, double r = 0) { Gdiplus::SolidBrush b(gc(c, a)); if (r <= 0) { g->FillRectangle(&b, f(x0), f(y0), f(x1 - x0), f(y1 - y0)); return; } Gdiplus::GraphicsPath p; round(p, x0, y0, x1, y1, r); g->FillPath(&b, &p); }
    void frame(double x0, double y0, double x1, double y1, Col c, double wd = 3, double r = 0, double a = 255) { Gdiplus::Pen q(gc(c, a), std::max(1.f, f(wd))); if (r <= 0) { g->DrawRectangle(&q, f(x0), f(y0), f(x1 - x0), f(y1 - y0)); return; } Gdiplus::GraphicsPath p; round(p, x0, y0, x1, y1, r); g->DrawPath(&q, &p); }
    void arrow(double x0, double y0, double x1, double y1, Col c = INK, double wd = 4, double head = 18, double a = 255) { double q = std::atan2(y1 - y0, x1 - x0); line(x0, y0, x1 - head * .8 * std::cos(q), y1 - head * .8 * std::sin(q), c, wd, a); poly({{x1, y1}, {x1 - head * std::cos(q - .42), y1 - head * std::sin(q - .42)}, {x1 - head * std::cos(q + .42), y1 - head * std::sin(q + .42)}}, c, a); }
    // text at x, y; align: -1 left, 0 middle, 1 right; always middle in height
    void text(double x, double y, const std::string& t, double size = 30, Col c = INK, int align = 0, bool bold = false, double a = 255, bool halo = false) {
        std::wstring s = wide(t); Gdiplus::SolidBrush b(gc(c, a)); double wd = width(t, size, bold), X = x - wd * (align + 1) / 2, Y = y - size * .665;
        if (halo) { Gdiplus::SolidBrush d(gc(BG, a)); for (int i = 0; i < 8; ++i) g->DrawString(s.c_str(), int(s.size()), font(size, bold), Gdiplus::PointF(f(X + size * .09 * std::cos(i * .7854)), f(Y + size * .09 * std::sin(i * .7854))), form(), &d); }
        g->DrawString(s.c_str(), int(s.size()), font(size, bold), Gdiplus::PointF(f(X), f(Y)), form(), &b);
    }
    double width(const std::string& t, double size = 30, bool bold = false) { std::wstring s = wide(t); Gdiplus::RectF r; g->MeasureString(s.c_str(), int(s.size()), font(size, bold), Gdiplus::PointF(0, 0), form(), &r); return r.Width / k; }
    double fit(const std::string& t, double size, double wd, bool bold = false) { while (size > 12 && width(t, size, bold) > wd) size -= 1; return size; }
    std::vector<std::string> wrap(const std::string& t, double size, double wd, bool bold = false) { std::vector<std::string> o(1); for (auto& q : split(t, ' ')) { if (q.empty()) continue; std::string n = o.back().empty() ? q : o.back() + " " + q; if (!o.back().empty() && width(n, size, bold) > wd) o.push_back(q); else o.back() = n; } return o; }
    void vtext(double x, double y, const std::string& t, double size = 28, Col c = DIM) { auto st = g->Save(); g->TranslateTransform(f(x), f(y)); g->RotateTransform(-90); text(0, 0, t, size, c); g->Restore(st); }
    void image(Gdiplus::Image* im, double x, double y, double wd, double hh, double sx = 0, double sy = 0, double sw = 1, double sh = 1) { double W = im->GetWidth(), H = im->GetHeight(); Gdiplus::ImageAttributes at; at.SetWrapMode(Gdiplus::WrapModeTileFlipXY); g->DrawImage(im, Gdiplus::RectF(f(x), f(y), f(wd), f(hh)), float(sx * W), float(sy * H), float(sw * W), float(sh * H), Gdiplus::UnitPixel, &at); }
private:
    std::map<int, std::unique_ptr<Gdiplus::Font>> fonts;
    Gdiplus::Font* font(double size, bool bold) { int px = std::max(5, int(std::lround(size * k * 4))); auto& q = fonts[px * 2 + bold]; if (!q) q.reset(new Gdiplus::Font(L"Segoe UI", px / 4.f, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel)); return q.get(); }
    Gdiplus::StringFormat* form() { if (!sf) { sf.reset(Gdiplus::StringFormat::GenericTypographic()->Clone()); sf->SetFormatFlags(sf->GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces | Gdiplus::StringFormatFlagsNoWrap); } return sf.get(); }
    std::unique_ptr<Gdiplus::StringFormat> sf;
    void round(Gdiplus::GraphicsPath& p, double x0, double y0, double x1, double y1, double r) { r = std::min(r, std::min(x1 - x0, y1 - y0) / 2); float d = f(2 * r); p.AddArc(f(x0), f(y0), d, d, 180, 90); p.AddArc(f(x1) - d, f(y0), d, d, 270, 90); p.AddArc(f(x1) - d, f(y1) - d, d, d, 0, 90); p.AddArc(f(x0), f(y1) - d, d, d, 90, 90); p.CloseFigure(); }
};
inline Col colour(double v, const std::string& map = "turbo") {                             // 0..1 -> colour
    static const std::map<std::string, std::vector<Col>> M = {{"turbo", {{48, 18, 59}, {70, 107, 227}, {40, 188, 235}, {50, 242, 152}, {164, 252, 60}, {237, 208, 39}, {251, 126, 33}, {210, 49, 5}, {122, 4, 3}}},
        {"viridis", {{68, 1, 84}, {72, 40, 120}, {62, 74, 137}, {49, 104, 142}, {38, 130, 142}, {31, 158, 137}, {53, 183, 121}, {109, 205, 89}, {180, 222, 44}, {253, 231, 37}}},
        {"inferno", {{8, 10, 30}, {40, 11, 84}, {101, 21, 110}, {159, 42, 99}, {212, 72, 66}, {245, 125, 21}, {250, 193, 39}, {252, 255, 164}}},
        {"coolwarm", {{59, 76, 192}, {123, 159, 249}, {192, 212, 245}, {221, 221, 221}, {242, 203, 183}, {238, 132, 104}, {180, 4, 38}}}};
    if (!std::isfinite(v)) return PANEL;
    auto it = M.find(map); auto& m = it == M.end() ? M.at("turbo") : it->second; double q = std::min(std::max(v, 0.), 1.) * double(m.size() - 1); size_t i = std::min(size_t(q), m.size() - 2); double f = q - double(i);
    return {int(m[i].r + (m[i + 1].r - m[i].r) * f), int(m[i].g + (m[i + 1].g - m[i].g) * f), int(m[i].b + (m[i + 1].b - m[i].b) * f)};
}
inline std::vector<double> ticks(double a, double b, int n = 6) {
    std::vector<double> o; double lo = std::min(a, b), hi = std::max(a, b); if (!std::isfinite(lo) || !std::isfinite(hi) || lo == hi) return {a};
    double s = std::pow(10., std::floor(std::log10((hi - lo) / n))), r = (hi - lo) / n / s; s *= r < 1.5 ? 1 : r < 3.5 ? 2 : r < 7.5 ? 5 : 10; for (double k = std::ceil(lo / s - 1e-9); k <= std::floor(hi / s + 1e-9); ++k) o.push_back(k == 0 ? 0 : k * s); return o;
}
inline std::string tlabel(double v, double lo, double hi) { double a = std::max(std::fabs(lo), std::fabs(hi)); std::string s = fmt(a < 1e6 && (a >= 1e-3 || a == 0) ? "%.6g" : "%.3g", v); swap_all(s, "-", "\xE2\x88\x92"); return s; }
struct Axis { double x0, x1, a, b; bool log; double operator()(double v) const { double q = log ? std::log10(std::max(v, 1e-300)) : v; return x0 + (q - a) / (b == a ? 1 : b - a) * (x1 - x0); } };

// ------------------------------------------------------------------------------------------------ the pictures
struct Vis { std::string caption; virtual ~Vis() {} virtual long long key(double u, double t) { (void)u; return std::lround(t * FPS); } virtual void draw(Canvas& c, double u, double t) = 0; virtual bool still() const { return false; }      // u: 0..1 through its time, t: seconds since it appeared
    double title(Canvas& c) const { if (caption.empty()) return 8; c.text(c.w / 2, 28, caption, c.fit(caption, 34, c.w - 60, true), ACC, 0, true); return 58; } };
typedef std::shared_ptr<Vis> Show;
struct Curve { std::vector<double> x, y; std::string name; int colour = -1; double width = 4; };
struct Strip { std::vector<double> x, lo, hi; int colour = 0; };
struct Mark { double x, y; std::string text; };
struct Line : Vis {                                                                          // curves that are drawn from left to right, then the marks appear
    std::vector<Curve> curves; std::vector<Strip> bands; std::vector<Mark> marks; std::vector<std::pair<double, std::string>> vlines, hlines; std::string xlabel, ylabel; bool logx = false, logy = false, dots = false; double xr[2] = {0, 0}, yr[2] = {0, 0};
    std::unique_ptr<Canvas> base; Axis X, Y; double bx[4]; int corner = 0; std::mutex m;
    long long key(double u, double) override { return std::lround(std::min(u / .55, 1.) * 4000) * 1000 + std::lround(std::min(std::max(0., u - .55) / .06 * 5, 5. * double(marks.size()) + 5)); }
    void setup(double k) {
        auto g = [](double v, bool l) { return l ? std::log10(std::max(v, 1e-300)) : v; }; double r[4] = {1e300, -1e300, 1e300, -1e300};
        auto add = [&](double x, double y) { if (std::isfinite(x) && std::isfinite(y) && (!logx || x > 0) && (!logy || y > 0)) { r[0] = std::min(r[0], x); r[1] = std::max(r[1], x); if (xr[0] == xr[1] || (x >= xr[0] && x <= xr[1])) { r[2] = std::min(r[2], y); r[3] = std::max(r[3], y); } } };
        for (auto& q : curves) for (size_t i = 0; i < q.x.size() && i < q.y.size(); ++i) add(q.x[i], q.y[i]);
        for (auto& q : bands) for (size_t i = 0; i < q.x.size(); ++i) { add(q.x[i], q.lo[i]); add(q.x[i], q.hi[i]); }
        if (r[0] > r[1]) { r[0] = r[2] = 0; r[1] = r[3] = 1; } if (xr[0] != xr[1]) { r[0] = xr[0]; r[1] = xr[1]; } if (r[0] == r[1]) { r[0] -= .5; r[1] += .5; } if (r[2] >= r[3]) { double c = r[2] > 1e299 ? 0 : r[2]; r[2] = c - .5; r[3] = c + .5; }
        if (yr[0] != yr[1]) { r[2] = yr[0]; r[3] = yr[1]; } else if (logy) { r[2] /= 1.3; r[3] *= 1.6; } else { double d = r[3] - r[2]; r[2] -= .05 * d; r[3] += (marks.empty() ? .07 : .16) * d; }
        base.reset(new Canvas(k)); Canvas& c = *base; double top = title(c); bx[0] = 168; bx[1] = top + 14; bx[2] = BW - 40; bx[3] = BH - 92; X = {bx[0], bx[2], g(r[0], logx), g(r[1], logx), logx}; Y = {bx[3], bx[1], g(r[2], logy), g(r[3], logy), logy};
        c.rect(bx[0], bx[1], bx[2], bx[3], PANEL);
        auto tk = [](double a, double b, bool l, int n) { std::vector<double> t; if (l && std::log10(b / a) >= 1) { int st = std::log10(b / a) > 9 ? int(std::ceil(std::log10(b / a) / 8)) : 1; for (int q = int(std::ceil(std::log10(a) - 1e-9)); q <= int(std::floor(std::log10(b) + 1e-9)); q += st) t.push_back(std::pow(10., q)); } else t = ticks(a, b, n); return t; };
        for (double v : tk(r[0], r[1], logx, 8)) { double q = X(v); c.line(q, bx[1], q, bx[3], GRID, 1.5); c.text(q, bx[3] + 24, tlabel(v, r[0], r[1]), 25); }
        for (double v : tk(r[2], r[3], logy, 6)) { double q = Y(v); c.line(bx[0], q, bx[2], q, GRID, 1.5); c.text(bx[0] - 12, q, tlabel(v, r[2], r[3]), 25, INK, 1); }
        c.frame(bx[0], bx[1], bx[2], bx[3], EDGE, 2); if (!xlabel.empty()) c.text((bx[0] + bx[2]) / 2, bx[3] + 62, xlabel, 29, DIM); if (!ylabel.empty()) c.vtext(bx[0] - 128, (bx[1] + bx[3]) / 2, ylabel);
        double lw = 0, lh = 14; for (auto& q : curves) if (!q.name.empty()) { lw = std::max(lw, c.width(q.name, 26) + 90); lh += 42; } long best = -1;                // the names go into the corner where they cover the least
        for (int k2 = 0; k2 < 4; ++k2) { double x0 = k2 & 1 ? bx[0] : bx[2] - lw, y0 = k2 & 2 ? bx[3] - lh : bx[1]; long hit = 0; auto on = [&](double x, double y) { double p = X(x), q = Y(y); if (p >= x0 && p <= x0 + lw && q >= y0 && q <= y0 + lh) ++hit; };
            for (auto& q : curves) { size_t n = std::min(q.x.size(), q.y.size()), st = std::max<size_t>(1, n / 600); for (size_t i = 0; i < n; i += st) if (std::isfinite(q.x[i]) && std::isfinite(q.y[i]) && (!logx || q.x[i] > 0) && (!logy || q.y[i] > 0)) on(q.x[i], q.y[i]); } for (auto& q : marks) { long h0 = hit; on(q.x, q.y); if (hit > h0) hit += 60; } if (best < 0 || hit < best) { best = hit; corner = k2; } }
    }
    void draw(Canvas& c, double u, double) override {
        if (!base || base->k != c.k) setup(c.k); c.g->DrawImage(base->bm.get(), 0, 0, base->bm->GetWidth(), base->bm->GetHeight()); double r = ease(u / .55), lim = bx[0] + r * (bx[2] - bx[0]) + .01; auto cy = [&](double v) { return std::min(std::max(Y(v), bx[1]), bx[3]); };
        for (auto& b : bands) { std::vector<Pt> p, q; for (size_t i = 0; i < b.x.size(); ++i) { double x = X(b.x[i]); if (x >= bx[0] - .5 && x <= lim && std::isfinite(b.lo[i]) && std::isfinite(b.hi[i])) { p.push_back({x, cy(b.hi[i])}); q.push_back({x, cy(b.lo[i])}); } } p.insert(p.end(), q.rbegin(), q.rend()); c.poly(p, COLS[b.colour % 6], 60); }
        for (auto& v : vlines) { double x = X(v.first); if (x >= bx[0] && x <= lim) { c.line(x, bx[1], x, bx[3], ACC, 2, 160); double w = c.width(v.second, 24); if (!v.second.empty()) c.text(x + (x + w + 12 > bx[2] ? -8 : 8), bx[3] - 24, v.second, 24, ACC, x + w + 12 > bx[2] ? 1 : -1, false, 255, true); } }
        for (auto& v : hlines) { double y = Y(v.first); if (y >= bx[1] && y <= bx[3]) { c.line({{bx[0], y}, {bx[2], y}}, ACC, 2.5, 200, true); if (!v.second.empty()) c.text(bx[0] + 16, y - 20, v.second, 24, ACC, -1, false, 255, true); } }
        for (size_t i = 0; i < curves.size(); ++i) { auto& q = curves[i]; Col col = COLS[(q.colour < 0 ? int(i) : q.colour) % 6]; std::vector<Pt> p; size_t n = std::min(q.x.size(), q.y.size());
            for (size_t j = 0; j <= n; ++j) { bool ok = j < n && std::isfinite(q.x[j]) && std::isfinite(q.y[j]) && (!logx || q.x[j] > 0) && (!logy || q.y[j] > 0); double x = ok ? X(q.x[j]) : 0; if (ok && (x > lim || x < bx[0] - .5)) ok = false;
                if (ok && dots) { c.circle(x, cy(q.y[j]), n < 1500 ? 4.5 : 3, col, 220); continue; } if (ok) p.push_back({x, cy(q.y[j])}); else { if (p.size() > 1) c.line(p, col, q.width); if (r < 1 && !p.empty() && p.back().first > lim - 40) c.glow(p.back().first, p.back().second, 16, col, 120); p.clear(); } } }
        int nl = 0; for (auto& q : curves) nl += !q.name.empty(); double y = corner & 2 ? bx[3] - 26 - 42 * (nl - 1) : bx[1] + 26; for (size_t i = 0; i < curves.size(); ++i) if (!curves[i].name.empty()) { double w = c.width(curves[i].name, 26), side = corner & 1 ? bx[0] + w + 88 : bx[2]; c.rect(side - w - 78, y - 19, side - 10, y + 19, BG, 190, 6); c.line(side - w - 68, y, side - w - 34, y, COLS[(curves[i].colour < 0 ? int(i) : curves[i].colour) % 6], 6); c.text(side - 20, y, curves[i].name, 26, INK, 1); y += 42; }
        for (size_t j = 0; j < marks.size(); ++j) { double a = ease((u - .56 - .06 * double(j)) / .06); if (a <= 0) continue; double x = X(marks[j].x), yy = cy(marks[j].y), w = c.width(marks[j].text, 27, true) / 2 + 14, tx = std::min(std::max(x, bx[0] + w), bx[2] - w), ty = yy - 60 > bx[1] ? yy - 36 : yy + 38; c.ring(x, yy, 11, 11, ACC, 4, 255 * a); c.rect(tx - w, ty - 20, tx + w, ty + 20, BG, 215 * a, 8); c.text(tx, ty, marks[j].text, 27, ACC, 0, true, 255 * a); }
    }
};
struct Heat : Vis {                                                                          // a map or waterfall: Z has ny rows of nx values, the first row at yr[0]
    std::vector<double> Z; int nx = 0, ny = 0; double xr[2] = {0, 1}, yr[2] = {0, 1}, lim[2] = {0, 0}; std::string xlabel, ylabel, zlabel, map = "turbo"; bool down = true; std::vector<std::string> xnames, ynames; std::unique_ptr<Canvas> base, full; double bx[4];
    long long key(double u, double) override { return std::lround(std::min(u / .6, 1.) * 4000); }
    void setup(double k) {
        double lo = lim[0], hi = lim[1]; if (lo == hi) { std::vector<double> q; for (double v : Z) if (std::isfinite(v)) q.push_back(v); std::sort(q.begin(), q.end()); lo = q.empty() ? 0 : q[size_t(double(q.size() - 1) * (q.size() > 50 ? .01 : 0))]; hi = q.empty() ? 1 : q[size_t(double(q.size() - 1) * (q.size() > 50 ? .997 : 1))]; if (lo == hi) { lo -= .5; hi += .5; } }
        base.reset(new Canvas(k)); Canvas& c = *base; double top = title(c); bx[0] = ynames.empty() ? 168 : 260; bx[1] = top + 14; bx[2] = BW - 190; bx[3] = BH - 92; Axis X{bx[0], bx[2], xr[0], xr[1], false}, Y{down ? bx[1] : bx[3], down ? bx[3] : bx[1], yr[0], yr[1], false}; c.rect(bx[0], bx[1], bx[2], bx[3], PANEL);
        if (xnames.empty()) for (double v : ticks(xr[0], xr[1], 8)) c.text(X(v), bx[3] + 24, tlabel(v, xr[0], xr[1]), 25); else for (size_t i = 0; i < xnames.size(); ++i) { double w = (bx[2] - bx[0]) / double(xnames.size()); c.text(bx[0] + w * (double(i) + .5), bx[3] + 24, xnames[i], c.fit(xnames[i], 25, w - 6)); }
        if (ynames.empty()) for (double v : ticks(yr[0], yr[1], 6)) c.text(bx[0] - 12, Y(v), tlabel(v, yr[0], yr[1]), 25, INK, 1); else for (size_t i = 0; i < ynames.size(); ++i) { double h = (bx[3] - bx[1]) / double(ynames.size()), q = down ? bx[1] + h * (double(i) + .5) : bx[3] - h * (double(i) + .5); c.text(bx[0] - 12, q, ynames[i], c.fit(ynames[i], 25, 235), INK, 1); }
        if (!xlabel.empty()) c.text((bx[0] + bx[2]) / 2, bx[3] + 62, xlabel, 29, DIM); if (!ylabel.empty() && ynames.empty()) c.vtext(bx[0] - 128, (bx[1] + bx[3]) / 2, ylabel);
        for (int i = 0; i < 128; ++i) { double h = (bx[3] - bx[1] - 20) / 128; c.rect(bx[2] + 26, bx[1] + 10 + h * i, bx[2] + 52, bx[1] + 10 + h * (i + 1) + .6, colour(1 - i / 127., map)); } c.frame(bx[2] + 26, bx[1] + 10, bx[2] + 52, bx[3] - 10, EDGE, 2);
        for (double v : ticks(lo, hi, 5)) c.text(bx[2] + 60, bx[3] - 10 - (v - lo) / (hi - lo) * (bx[3] - bx[1] - 20), tlabel(v, lo, hi), 23, INK, -1); if (!zlabel.empty()) c.vtext(bx[2] + 160, (bx[1] + bx[3]) / 2, zlabel, 26);
        Gdiplus::Bitmap im(nx, ny, PixelFormat32bppARGB); for (int j = 0; j < ny; ++j) for (int i = 0; i < nx; ++i) im.SetPixel(i, down ? j : ny - 1 - j, Canvas::gc(colour((Z[size_t(j) * size_t(nx) + size_t(i)] - lo) / (hi - lo), map)));
        full.reset(new Canvas(k, bx[2] - bx[0], bx[3] - bx[1])); full->g->SetInterpolationMode(nx > 150 ? Gdiplus::InterpolationModeHighQualityBilinear : Gdiplus::InterpolationModeNearestNeighbor); full->image(&im, 0, 0, bx[2] - bx[0], bx[3] - bx[1]);
    }
    void draw(Canvas& c, double u, double) override {
        if (!base || base->k != c.k) setup(c.k); c.g->DrawImage(base->bm.get(), 0, 0, base->bm->GetWidth(), base->bm->GetHeight()); double r = ease(u / .6), H = bx[3] - bx[1], h = H * r; auto st = c.g->Save(); double y0 = down ? bx[1] : bx[3] - h; c.g->SetClip(Gdiplus::RectF(c.f(bx[0]), c.f(y0), c.f(bx[2] - bx[0]), c.f(h)));
        c.image(full->bm.get(), bx[0], bx[1], bx[2] - bx[0], H); c.g->Restore(st); c.frame(bx[0], bx[1], bx[2], bx[3], EDGE, 2); if (r < 1) { double y = down ? bx[1] + h : bx[3] - h; c.line(bx[0], y, bx[2], y, ACC, 4); }
    }
};
struct Bars : Vis {                                                                          // v[series][bar]
    std::vector<std::string> names, series; std::vector<std::vector<double>> v, err; std::string ylabel, format = "%.3g"; double hline = NAN; std::string hname;
    long long key(double, double t) override { return std::lround(std::min(t, 3.4) * FPS); }
    void draw(Canvas& c, double, double t) override {
        size_t m = v.size(), n = names.size(); double hi = std::isfinite(hline) ? hline : -1e300, lo = 0; for (size_t j = 0; j < m; ++j) for (size_t i = 0; i < n; ++i) if (std::isfinite(v[j][i])) { double e = err.size() > j && std::isfinite(err[j][i]) ? err[j][i] : 0; hi = std::max(hi, v[j][i] + e); lo = std::min(lo, v[j][i] - e); } if (!(hi > lo)) hi = lo + 1; bool all = lo < 0 && hi <= 0; if (all) hi = 0;
        double top = title(c), x0 = 168, y0 = top + 14 + (series.empty() ? 0 : 44), x1 = BW - 40, y1 = BH - 92; Axis Y{y1, y0, lo * 1.12, all ? -lo * .06 : hi * 1.14, false}; c.rect(x0, y0, x1, y1, PANEL); for (double q : ticks(lo, hi, 6)) { c.line(x0, Y(q), x1, Y(q), GRID, 1.5); c.text(x0 - 12, Y(q), tlabel(q, lo, hi), 25, INK, 1); } c.frame(x0, y0, x1, y1, EDGE, 2); if (!ylabel.empty()) c.vtext(x0 - 128, (y0 + y1) / 2, ylabel);
        double w = (x1 - x0) / double(n), b = w * .74 / double(m);
        for (size_t i = 0; i < n; ++i) { auto L = c.wrap(names[i], 26, w - 8); double s = 26; for (auto& l : L) s = std::min(s, c.fit(l, 26, w - 8)); for (size_t q = 0; q < L.size() && q < 2; ++q) c.text(x0 + w * (double(i) + .5), y1 + 28 + 32 * double(q), L[q], s);
            for (size_t j = 0; j < m; ++j) { double g = ease((t - .3 - 1.2 * double(i) / double(n)) / .9), y = v[j][i] * g, x = x0 + w * (double(i) + .13) + b * double(j); if (!std::isfinite(y)) continue; c.rect(x + 2, std::min(Y(y), Y(0)), x + b - 2, std::max(Y(y), Y(0)), COLS[m > 1 ? j % 6 : 0]); bool e = err.size() > j && std::isfinite(err[j][i]);
                if (e && g > .98) c.line(x + b / 2, Y(v[j][i] - err[j][i]), x + b / 2, Y(v[j][i] + err[j][i]), INK, 3); if (g > .98 && b > 34) { std::string q = fmt(format.c_str(), v[j][i]); swap_all(q, "-", "\xE2\x88\x92"); double s = c.fit(q, std::min(26., b * .42), b * 1.25), z = Y(v[j][i]), h0 = std::fabs(z - Y(0)); if (e && h0 > 60) c.text(x + b / 2, (z - Y(0)) * .3 + Y(0), q, c.fit(q, std::min(30., b * .42), b - 14), BG, 0, true); else c.text(x + b / 2 + (e ? 26 : 0), v[j][i] >= 0 ? z - 18 : z + 18, q, s, INK, e ? -1 : 0, false, 255, true); } } }
        double x = x0; for (size_t j = 0; j < series.size(); ++j) { c.rect(x, top + 14, x + 30, top + 42, COLS[j % 6]); c.text(x + 40, top + 28, series[j], 27, INK, -1); x += c.width(series[j], 27) + 90; }
        if (std::isfinite(hline)) { double y = Y(hline), wd = c.width(hname, 26); c.line(x0, y, x1, y, ACC, 3); c.rect(x0 + 8, y - 42, x0 + wd + 28, y - 6, BG, 200, 6); c.text(x0 + 18, y - 24, hname, 26, ACC, -1); }
    }
};
struct Facts : Vis {                                                                         // up to six numbers, each with a few words
    std::vector<std::pair<std::string, std::string>> items;
    long long key(double, double t) override { return std::lround(std::min(t, .8 + .45 * double(items.size())) * FPS); }
    void draw(Canvas& c, double, double t) override {
        int n = int(items.size()), cols = n <= 3 ? n : (n + 1) / 2, rows = n <= 3 ? 1 : 2; if (!n) return; double top = title(c) + 20, w = std::min(620., (BW - 40. * (cols + 1)) / cols), h = std::min(400., (BH - top - 40 - 30 * (rows - 1)) / rows), x0 = (BW - cols * w - 40 * (cols - 1)) / 2, y0 = top + (BH - top - rows * h - 30 * (rows - 1)) / 2;
        for (int i = 0; i < n; ++i) { double q = ease((t - .2 - .45 * i) / .6); if (q <= 0) continue; double x = x0 + (i % cols) * (w + 40), y = y0 + (i / cols) * (h + 30) + 24 * (1 - q); c.rect(x, y, x + w, y + h, PANEL, 255 * q, 22); c.frame(x, y, x + w, y + h, ACC, 3, 22, 255 * q); c.text(x + w / 2, y + h * .36, items[size_t(i)].first, c.fit(items[size_t(i)].first, 78, w - 50, true), ACC, 0, true, 255 * q); auto L = c.wrap(items[size_t(i)].second, 31, w - 56); for (size_t j = 0; j < L.size(); ++j) c.text(x + w / 2, y + h * .63 + 38 * double(j), L[j], 31, INK, 0, false, 255 * q); }
    }
};
struct Cards : Vis {                                                                         // up to five cards with a heading and short lines
    std::vector<std::pair<std::string, std::vector<std::string>>> items;
    long long key(double, double t) override { return std::lround(std::min(t, 1. + .6 * double(items.size())) * FPS); }
    void draw(Canvas& c, double, double t) override {
        int n = int(items.size()); if (!n) return; double top = title(c) + 24, w = std::min(600., (BW - 36. * (n + 1)) / n), x0 = (BW - n * w - 36 * (n - 1)) / 2, h = 0;
        for (auto& it : items) { double q = 150 + 46. * double(c.wrap(it.first, 38, w - 40, true).size()); for (auto& p : it.second) q += double(c.wrap(p, 30, w - 50).size()) * 37.5 + 16; h = std::max(h, q); } h = std::min(BH - top - 40, h); top += std::max(0., (BH - top - 40 - h) * .4);
        for (int i = 0; i < n; ++i) { double q = ease((t - .2 - .6 * i) / .7); if (q <= 0) continue; double x = x0 + i * (w + 36), y = top + 24 * (1 - q); c.rect(x, y, x + w, y + h, PANEL, 255 * q, 22); c.frame(x, y, x + w, y + h, ACC, 3, 22, 255 * q); double Y = y + 56; for (auto& l : c.wrap(items[size_t(i)].first, 38, w - 40, true)) { c.text(x + w / 2, Y, l, 38, ACC, 0, true, 255 * q); Y += 46; } Y += 16; double size = 30;
            auto need = [&](double s) { double z = 0; for (auto& p : items[size_t(i)].second) z += double(c.wrap(p, s, w - 50).size()) * s * 1.25 + 16; return z; }; while (size > 20 && Y + need(size) > y + h - 20) size -= 1; for (auto& p : items[size_t(i)].second) { for (auto& l : c.wrap(p, size, w - 50)) { c.text(x + w / 2, Y, l, size, INK, 0, false, 255 * q); Y += size * 1.25; } Y += 16; } }
    }
};
struct Text : Vis {                                                                          // the lines of a command window, as they were printed; 'hot' ones are marked
    std::vector<std::string> lines; std::set<int> hot; std::wstring face = L"Consolas";
    long long key(double u, double) override { return std::lround(std::min(1., u / .7) * double(lines.size() + 1)) * 2 + (u > .72); }
    void draw(Canvas& c, double u, double) override {
        double top = title(c) + 6; size_t n = lines.size(), longest = 20; for (auto& l : lines) longest = std::max(longest, wide(l).size()); double size = std::min(40., (BH - top - 80) / (double(std::max(n, size_t(6))) * 1.28)); std::unique_ptr<Gdiplus::Font> f; Gdiplus::RectF r;
        std::wstring probe(longest, L'0'); for (;; size -= 1) { f.reset(new Gdiplus::Font(face.c_str(), c.f(size), Gdiplus::FontStyleRegular, Gdiplus::UnitPixel)); c.g->MeasureString(probe.c_str(), int(probe.size()), f.get(), Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic(), &r); if (r.Width / c.k < BW - 150 || size < 10) break; }
        double H = std::min(BH - 10 - top, double(n) * size * 1.28 + 56); top += std::max(0., (BH - 10 - top - H) * .35); c.rect(30, top, BW - 30, top + H, {4, 10, 24}, 255, 14); c.frame(30, top, BW - 30, top + H, EDGE, 2, 14); double y = top + 28; size_t show = size_t(std::min(1., u / .7) * double(n) + .999); Gdiplus::StringFormat sf(Gdiplus::StringFormat::GenericTypographic()); sf.SetFormatFlags(sf.GetFormatFlags() | Gdiplus::StringFormatFlagsMeasureTrailingSpaces | Gdiplus::StringFormatFlagsNoWrap);
        for (size_t i = 0; i < n && i < show; ++i, y += size * 1.28) { bool h = u > .72 && hot.count(int(i)); if (h) c.rect(44, y - 3, BW - 44, y + size * 1.22, ACC, 45, 6); std::wstring s = wide(lines[i]); Gdiplus::SolidBrush b(Canvas::gc(h ? ACC : Col{205, 225, 215})); c.g->DrawString(s.c_str(), int(s.size()), f.get(), Gdiplus::PointF(c.f(66), c.f(y)), &sf, &b); }
    }
};
struct Shot : Vis {                                                                          // a picture of a window: slowly closer, or towards the part 'focus' (x0, y0, x1, y1 as fractions); 'mark' gets a frame
    std::shared_ptr<Gdiplus::Bitmap> im; double focus[4] = {0, 0, 0, 0}, mark[4] = {0, 0, 0, 0};
    long long key(double u, double t) override { bool f = focus[2] > 0; return std::lround(ease(f ? (t - .8) / 3.2 : u) * 8000) * 100 + (mark[2] > 0 ? std::lround(std::min(t, 5.) * 10) : 0); }
    void draw(Canvas& c, double u, double t) override {
        double top = caption.empty() ? 6 : title(c), W = im->GetWidth(), H = im->GetHeight(), r = W / H, aw = BW, ah = BH - top - 6, w = aw / ah < r ? aw : ah * r, h = w / r, x = (BW - w) / 2, y = top + (ah - h) / 2; bool f = focus[2] > 0; double e = ease(f ? (t - .8) / 3.2 : u), z[4] = {.012, .012, .988, .988};
        if (f) { double cx = (focus[0] + focus[2]) / 2, cy = (focus[1] + focus[3]) / 2, s = std::min(1., std::max(focus[2] - focus[0], focus[3] - focus[1])); z[0] = std::min(std::max(cx - s / 2, 0.), 1 - s); z[1] = std::min(std::max(cy - s / 2, 0.), 1 - s); z[2] = z[0] + s; z[3] = z[1] + s; } double q[4] = {z[0] * e, z[1] * e, 1 + (z[2] - 1) * e, 1 + (z[3] - 1) * e};
        c.rect(x - 3, y - 3, x + w + 3, y + h + 3, {90, 120, 175}); c.g->SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); c.image(im.get(), x, y, w, h, q[0], q[1], q[2] - q[0], q[3] - q[1]); c.g->SetInterpolationMode(Gdiplus::InterpolationModeBilinear);
        if (mark[2] > 0) { double a = ease((t - 1.2) / .8); auto X = [&](double v) { return x + (v - q[0]) / (q[2] - q[0]) * w; }; auto Y = [&](double v) { return y + (v - q[1]) / (q[3] - q[1]) * h; }; if (a > 0) c.frame(X(mark[0]), Y(mark[1]), X(mark[2]), Y(mark[3]), ACC, 6 + 2 * std::sin(std::min(t, 5.) * 3), 10, 255 * a); }
    }
};
struct Art : Vis { std::function<void(Canvas&, double, double)> f; void draw(Canvas& c, double u, double t) override { f(c, u, t); title(c); } };     // a moving drawing of your own
inline Show art(const std::string& caption, std::function<void(Canvas&, double, double)> f) { auto a = std::make_shared<Art>(); a->caption = caption; a->f = std::move(f); return a; }
inline Show facts(const std::string& caption, std::vector<std::pair<std::string, std::string>> items) { auto a = std::make_shared<Facts>(); a->caption = caption; a->items = std::move(items); return a; }
inline Show cards(const std::string& caption, std::vector<std::pair<std::string, std::vector<std::string>>> items) { auto a = std::make_shared<Cards>(); a->caption = caption; a->items = std::move(items); return a; }
inline Show textshot(const std::string& caption, const std::string& t, std::set<int> hot = {}) { auto a = std::make_shared<Text>(); a->caption = caption; std::string s = t; swap_all(s, "\r", ""); while (!s.empty() && s.back() == '\n') s.pop_back(); a->lines = split(s, '\n'); a->hot = std::move(hot); return a; }
// a picture of a window of this program, also when another window lies over it
inline Show window_shot(HWND w, const std::string& caption = "", const double* focus = nullptr, const double* mark = nullptr) {
    need_gdi(); RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN); RECT r, cr; GetWindowRect(w, &r); GetClientRect(w, &cr); POINT o{0, 0}; ClientToScreen(w, &o); int W = r.right - r.left, H = r.bottom - r.top; HDC d = GetDC(w), m = CreateCompatibleDC(d); HBITMAP b = CreateCompatibleBitmap(d, W, H); HGDIOBJ old = SelectObject(m, b);
    for (int go = 0; go < 25; ++go) {                                                          // on a busy PC the window may not be painted yet: an empty picture is taken again
        PrintWindow(w, m, 2); std::map<COLORREF, int> tint; int all = 0; for (int y = 1; y < 24; ++y) for (int x = 1; x < 24; ++x, ++all) ++tint[GetPixel(m, o.x - r.left + cr.right * x / 24, o.y - r.top + cr.bottom * y / 24)]; int most = 0; for (auto& q : tint) most = std::max(most, q.second);
        if (most < all * .985) break; Sleep(80); MSG q; while (PeekMessageW(&q, nullptr, WM_PAINT, WM_PAINT, PM_REMOVE)) DispatchMessageW(&q); RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    }
    SelectObject(m, old);
    auto s = std::make_shared<Shot>(); { Gdiplus::Bitmap q(b, nullptr); s->im.reset(q.Clone(Gdiplus::Rect(o.x - r.left, o.y - r.top, cr.right, cr.bottom), PixelFormat32bppRGB)); } DeleteObject(b); DeleteDC(m); ReleaseDC(w, d); s->caption = caption; for (int i = 0; i < 4; ++i) { if (focus) s->focus[i] = focus[i]; if (mark) s->mark[i] = mark[i]; } return s;
}
inline Show file_shot(const std::wstring& path, const std::string& caption = "", const double* focus = nullptr) {                // a picture from a file; nullptr if it cannot be read
    need_gdi(); Gdiplus::Bitmap q(path.c_str()); if (q.GetLastStatus() != Gdiplus::Ok || !q.GetWidth()) return nullptr; auto s = std::make_shared<Shot>(); double k = std::min(1., 2600. / q.GetWidth()); int W = int(q.GetWidth() * k), H = int(q.GetHeight() * k); s->im.reset(new Gdiplus::Bitmap(W, H, PixelFormat32bppRGB)); Gdiplus::Graphics g(s->im.get()); g.Clear(Gdiplus::Color(255, 255, 255)); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); g.DrawImage(&q, 0, 0, W, H); s->caption = caption; if (focus) for (int i = 0; i < 4; ++i) s->focus[i] = focus[i]; return s;
}

// ------------------------------------------------------------------------------------------------ what a pack is made of
struct Say { int depth; std::string text; Show show = nullptr; };                              // text that starts with "+" is only used together with the line before it
struct Scene { std::string title, badge = "PROG", badgetext; Show show; std::vector<Say> say; int rank = 1; int card = 0; };     // badge: REAL, DATA, SIM, ILL or PROG
struct Pack {
    std::string name, version, tagline, credits, hint; std::function<std::vector<Scene>()> tour, results; std::vector<Say> opening_tour, opening_results, opening_both, closing, bridge; Show title_picture, end_picture;
    std::function<void()> begin, end;                                                           // called before and after the pictures of the program are taken (for example to put a page back)
};
struct Job { std::string name, version, subtitle, credits, kind; std::vector<Scene> scenes; std::vector<std::vector<int>> pick; double est = 0; int minutes = 0; int W = 1280, H = 720; bool captions = true, music = true; std::wstring out; };
inline std::string plus(const std::string& t) { return !t.empty() && t[0] == '+' ? t.substr(1) : t; }
inline double cost(const Scene& s, const std::set<int>& js, const std::function<double(const std::string&)>& dur) { if (js.empty()) return 0; double t = PAUSE_SCENE; for (int j : js) t += dur(plus(s.say[size_t(j)].text)) + .25; return t; }
inline std::vector<std::vector<int>> choose(const std::vector<Scene>& S, double target, double* est = nullptr, const std::function<double(const std::string&)>& dur = seconds) {     // which lines fit: depth 1 of every scene first, then 2, then 3. target 0: everything
    struct U { int first, depth, rank, i, j; }; std::vector<U> u; std::vector<std::set<int>> p(S.size()); double tot = LEAD + TAIL;
    for (size_t i = 0; i < S.size(); ++i) for (size_t j = 0; j < S[i].say.size(); ++j) u.push_back({S[i].card && S[i].say[j].depth == 1 ? 0 : 1, S[i].say[j].depth, S[i].rank, int(i), int(j)});
    std::stable_sort(u.begin(), u.end(), [](const U& a, const U& b) { return std::tie(a.first, a.depth, a.rank) < std::tie(b.first, b.depth, b.rank); });
    for (auto& q : u) { auto& s = S[size_t(q.i)]; auto& have = p[size_t(q.i)]; if (s.say[size_t(q.j)].text[0] == '+' && !have.count(q.j - 1)) continue; auto now = have; now.insert(q.j); double more = cost(s, now, dur) - cost(s, have, dur); if (!q.first || target <= 0 || tot + more <= target) { have = now; tot += more; } }
    std::vector<std::vector<int>> o; for (auto& q : p) o.emplace_back(q.begin(), q.end()); if (est) *est = tot; return o;
}
inline std::string today() { SYSTEMTIME t; GetLocalTime(&t); static const char* const M[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"}; return std::to_string(t.wDay) + " " + M[t.wMonth - 1] + " " + std::to_string(t.wYear); }
// from a pack to a job; runs in the program's own thread, because the pack takes pictures of its windows. minutes 0: everything
inline Job gather(const Pack& P, const std::string& kind, int minutes) {
    struct Guard { const Pack& p; Guard(const Pack& q) : p(q) { if (p.begin) p.begin(); } ~Guard() { if (p.end) p.end(); } } guard(P); Job J; std::vector<Scene> T, R; if (kind != "results" && P.tour) T = P.tour();
    if (kind != "tour") { if (P.results) R = P.results(); if (R.empty()) throw NoData(P.hint.empty() ? "There are no results to show yet." : P.hint); }
    std::vector<Scene> S = kind == "tour" ? T : R; auto pic = [](const std::vector<Scene>& L, bool last) -> Show { for (size_t i = 0; i < L.size(); ++i) { auto& s = L[last ? L.size() - 1 - i : i]; if (s.show && !dynamic_cast<Cards*>(s.show.get()) && !dynamic_cast<Facts*>(s.show.get())) return s.show; } return nullptr; };
    Scene a, z; a.card = 1; z.card = 2; auto& op = kind == "results" && !P.opening_results.empty() ? P.opening_results : kind == "both" && !P.opening_both.empty() ? P.opening_both : P.opening_tour; a.say = op.empty() ? std::vector<Say>{{1, "This is " + P.name + ", from Lichfield Radio Observatory."}} : op;
    z.say = P.closing.empty() ? std::vector<Say>{{1, P.name + " is amateur-made software, and always a beta. Check what it tells you before you rely on it. Thank you for watching."}} : P.closing; for (auto* q : {&a, &z}) for (auto& x : q->say) if (x.depth < 1) x.depth = 1;
    if (kind == "both") {
        if (minutes) { auto all = [](const Scene& s) { std::set<int> k; for (size_t i = 0; i < s.say.size(); ++i) k.insert(int(i)); return k; }; double lim = minutes * 60. - cost(a, all(a), seconds) - cost(z, all(z), seconds) - LEAD - TAIL, ct, cr; choose(T, 0, &ct); choose(R, 0, &cr); double h = lim / 2, bt = h, br = h; if (std::min(ct, cr) < h) { if (ct < cr) { bt = ct; br = lim - ct; } else { br = cr; bt = lim - cr; } }
            auto cut = [](std::vector<Scene> L, double b) { auto p = choose(L, b * 1.06 + LEAD + TAIL); std::vector<Scene> o; for (size_t i = 0; i < L.size(); ++i) if (!p[i].empty()) { Scene s = L[i]; s.say.clear(); for (int j : p[i]) s.say.push_back(L[i].say[size_t(j)]); o.push_back(s); } return o; }; T = cut(T, bt); R = cut(R, br); }
        if (!R.empty()) R[0].say.insert(R[0].say.begin(), P.bridge.empty() ? Say{1, "So much for the program. Now for the results themselves."} : P.bridge[0]); S = T; S.insert(S.end(), R.begin(), R.end());
    }
    a.show = P.title_picture ? P.title_picture : pic(S, false); z.show = P.end_picture ? P.end_picture : pic(S, true); S.insert(S.begin(), a); S.push_back(z);
    J.name = P.name; J.version = P.version; J.credits = P.credits; J.kind = kind; J.minutes = minutes; J.subtitle = kind == "tour" ? (P.tagline.empty() ? "A tour of the program" : P.tagline) : kind == "results" ? "Results from the program" : "The program, and its results"; J.scenes = S; J.pick = choose(S, minutes * 60 * 1.06, &J.est); return J;
}
struct Turn { int i, j; char who; std::string text; };
inline std::vector<Turn> turns(const std::vector<Scene>& S, const std::vector<std::vector<int>>& pick) {          // the voices change after 25 to 50 words, after a question, and usually with a new scene
    static const std::set<std::string> link = {"It", "They", "But", "So", "And", "That", "This", "These", "Those", "Its", "Their", "Then", "Or"}; std::vector<Turn> o; char who = 'f'; int n = 0; bool asked = false; auto flip = [&] { who = who == 'f' ? 'm' : 'f'; n = 0; };
    for (size_t i = 0; i < S.size(); ++i) { if (n >= 14 && !pick[i].empty()) flip(); for (int j : pick[i]) for (auto& q : sentences(plus(S[i].say[size_t(j)].text))) { int w = nwords(q); std::string f = q.substr(0, q.find_first_of(" ,'")); if ((n && (n >= 26 || n + w > 52 || (asked && n > 5)) && !link.count(f)) || n + w > 75) flip(); o.push_back({int(i), j, who, q}); n += w; asked = q.back() == '?'; } }
    return o;
}
inline std::string words(const Job& J) {
    std::string o = J.name + " " + J.version + " - " + J.subtitle + "\nAbout " + span(J.est) + ".\n"; int last = -1; char who = 0;
    for (auto& t : turns(J.scenes, J.pick)) { if (t.i != last) { auto& s = J.scenes[size_t(t.i)]; o += "\n\n[" + (s.card == 1 ? "Title" : s.card == 2 ? "Closing card" : s.title) + "]"; last = t.i; who = 0; } if (t.who != who) { o += std::string("\n") + (t.who == 'f' ? "Female voice: " : "Male voice: ") + t.text; who = t.who; } else o += " " + t.text; } return o + "\n";
}

// ------------------------------------------------------------------------------------------------ files, voices, sound
inline void put_file(const std::wstring& p, const std::string& t) { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) throw std::runtime_error("This file cannot be written: " + utf8(p)); DWORD n; WriteFile(h, t.data(), DWORD(t.size()), &n, nullptr); CloseHandle(h); }
inline bool get_file(const std::wstring& p, std::string& t) { HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER s; GetFileSizeEx(h, &s); t.resize(size_t(s.QuadPart)); DWORD n = 0; BOOL ok = t.empty() || ReadFile(h, &t[0], DWORD(t.size()), &n, nullptr); CloseHandle(h); return ok && n == t.size(); }
inline bool is_file(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
struct Work { std::wstring dir; Work() { wchar_t t[MAX_PATH + 1]; GetTempPathW(MAX_PATH, t); static std::atomic<int> n{0}; dir = std::wstring(t) + L"lro_film_" + std::to_wstring(GetCurrentProcessId()) + L"_" + std::to_wstring(++n); CreateDirectoryW(dir.c_str(), nullptr); }     // a folder of its own, removed with everything in it
    ~Work() { for (int k = 0; k < 40; ++k) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW((dir + L"\\" + f.cFileName).c_str()); while (FindNextFileW(h, &f)); FindClose(h); } if (RemoveDirectoryW(dir.c_str())) return; Sleep(150); } } };
typedef std::function<void(double, const std::string&)> Progress; typedef std::function<bool()> Stop;
struct Spoken { std::string id; char who; std::string text; };
inline std::string speak(const std::vector<Spoken>& items, const std::wstring& dir, const Progress& tell, const Stop& stop) {      // writes <id>.wav for every line; returns the names of the two voices, "" when there is no voice
    std::string say; std::vector<std::wstring> wait; for (auto& q : items) { std::wstring f = dir + L"\\" + wide(q.id) + L".wav"; if (is_file(f)) continue; say += q.id + "\t" + q.who + "\t" + q.text + "\n"; wait.push_back(f); }
    std::string names; if (wait.empty()) { get_file(dir + L"\\voices.txt", names); return names; }
    put_file(dir + L"\\say.txt", say); put_file(dir + L"\\rules.txt", VOICE_RULES); put_file(dir + L"\\say.ps1", VOICE_SCRIPT); DeleteFileW((dir + L"\\said.ok").c_str()); wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring cmd = L"\"" + std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoProfile -ExecutionPolicy Bypass -File \"" + dir + L"\\say.ps1\" -Dir \"" + dir + L"\""; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; std::vector<wchar_t> c(cmd.begin(), cmd.end()); c.push_back(0);
    if (!CreateProcessW(nullptr, c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi)) return ""; size_t done = 0; bool halt = false;
    while (WaitForSingleObject(pi.hProcess, 250) == WAIT_TIMEOUT) { while (done < wait.size() && is_file(wait[done])) ++done; tell(2 + 13. * double(done) / double(wait.size()), "speaking the words (" + std::to_string(done) + " of " + std::to_string(wait.size()) + ")"); if (stop()) { halt = true; TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 5000); break; } }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess); if (halt) throw Stopped(); if (!is_file(dir + L"\\said.ok")) return ""; get_file(dir + L"\\voices.txt", names); if (names.compare(0, 3, "\xEF\xBB\xBF") == 0) names.erase(0, 3); return names;
}
static const int RATE = 48000;
inline std::vector<float> read_wav(const std::wstring& p) {                                   // one line of speech at 48,000 samples a second, silence cut off, always equally loud
    std::string t; if (!get_file(p, t) || t.size() < 44 || t.compare(0, 4, "RIFF")) return {}; size_t k = 12; int ch = 1, sr = 16000, bits = 16; std::vector<float> a;
    while (k + 8 <= t.size()) { uint32_t n; std::memcpy(&n, &t[k + 4], 4); if (!t.compare(k, 4, "fmt ")) { uint16_t c, b; uint32_t s; std::memcpy(&c, &t[k + 10], 2); std::memcpy(&s, &t[k + 12], 4); std::memcpy(&b, &t[k + 22], 2); ch = c; sr = int(s); bits = b; } else if (!t.compare(k, 4, "data") && bits == 16 && ch > 0) { size_t m = std::min(size_t(n), t.size() - k - 8) / 2 / size_t(ch); for (size_t i = 0; i < m; ++i) { double s = 0; for (int c = 0; c < ch; ++c) { int16_t v; std::memcpy(&v, &t[k + 8 + 2 * (i * size_t(ch) + size_t(c))], 2); s += v; } a.push_back(float(s / ch / 32768)); } } k += 8 + n + (n & 1); }
    if (a.empty()) return a; std::vector<float> o(size_t(double(a.size()) * RATE / sr)); auto at = [&](long i) { return double(a[size_t(std::min(std::max(i, 0L), long(a.size()) - 1))]); };
    for (size_t i = 0; i < o.size(); ++i) { double x = double(i) * sr / RATE; long q = long(x); double f = x - double(q), p0 = at(q - 1), p1 = at(q), p2 = at(q + 1), p3 = at(q + 2); o[i] = float(p1 + .5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0)))); }
    size_t b = 0, e = o.size(); while (b < e && std::fabs(o[b]) <= .006f) ++b; while (e > b && std::fabs(o[e - 1]) <= .006f) --e; b -= std::min(b, size_t(RATE * .05)); e = std::min(o.size(), e + size_t(RATE * .12)); o = std::vector<float>(o.begin() + long(b), o.begin() + long(e));
    size_t n = RATE / 50; std::vector<double> r; for (size_t i = 0; i + n <= o.size(); i += n) { double s = 0; for (size_t q = 0; q < n; ++q) s += double(o[i + q]) * o[i + q]; r.push_back(std::sqrt(s / double(n))); } double top = r.empty() ? 0 : *std::max_element(r.begin(), r.end()), s = 0, m = 0; for (double v : r) if (v > top * .06) { s += v * v; ++m; }
    double g = m ? .115 / std::sqrt(s / m) : 1, pk = 0; for (float v : o) pk = std::max(pk, std::fabs(double(v)) * g); if (pk > .92) g *= .92 / pk; for (float& v : o) v = float(v * g); return o;
}

// ------------------------------------------------------------------------------------------------ the timetable: when each scene, picture and caption comes
struct Cap { double a, b; std::string text; char who; }; struct Seg { double t; Show show; }; struct Plan { std::string title, badge, badgetext; int card; double t0, t1; std::vector<Seg> seg; };
struct Table { std::vector<Plan> scenes; std::vector<Cap> caps; double total = 0; std::vector<float> audio; std::string voices; };
inline void captions(std::vector<Cap>& o, const std::string& q, double a, double b, char who) {
    std::vector<std::string> P(1), F; if (q.size() > 115) { std::string cur; for (size_t i = 0; i < q.size(); ++i) { cur += q[i]; if (std::strchr(",;:", q[i]) && i + 1 < q.size() && q[i + 1] == ' ') { ++i; if (!P.back().empty() && P.back().size() + cur.size() > 114) P.push_back(cur); else P.back() += (P.back().empty() ? "" : " ") + cur; cur.clear(); } } if (!P.back().empty() && P.back().size() + cur.size() > 114) P.push_back(cur); else P.back() += (P.back().empty() ? "" : " ") + cur; } else P[0] = q;
    for (auto x : P) { while (x.size() > 150) { size_t k = x.rfind(' ', x.size() / 2 + 20); if (k == std::string::npos || !k) break; F.push_back(x.substr(0, k)); x = x.substr(k + 1); } if (!x.empty()) F.push_back(x); } double n = 0, s = 0; for (auto& x : F) n += double(x.size()) + 6; for (auto& x : F) { double e = s + double(x.size()) + 6; o.push_back({a + (b - a) * s / n, a + (b - a) * e / n, x, who}); s = e; }
}
inline Table timetable(Job& J, const std::wstring& dir, const Progress& tell, const Stop& stop, bool silent = false) {
    auto& S = J.scenes; std::map<std::string, std::vector<float>> snd; Table R; auto id = [](const Turn& t) { uint32_t h = 2166136261u; for (unsigned char c : t.text) h = (h ^ c) * 16777619u; char b[60]; std::snprintf(b, sizeof b, "%02d_%02d_%c_%08x", t.i, t.j, t.who, h); return std::string(b); };
    auto voice = [&](const std::vector<Turn>& T) { std::vector<Spoken> q; for (auto& t : T) q.push_back({id(t), t.who, t.text}); if (!silent) R.voices = speak(q, dir, tell, stop); };
    auto clip = [&](const Turn& t) -> std::vector<float>& { auto& c = snd[id(t)]; if (c.empty()) { if (!R.voices.empty()) c = read_wav(dir + L"\\" + wide(id(t)) + L".wav"); if (c.empty()) c.assign(size_t(RATE * (silent ? seconds(t.text) : .7 + nwords(t.text) / 2.6)), 0.f); } return c; };
    std::vector<Turn> T = turns(S, J.pick); std::map<int, std::vector<std::pair<double, int>>> by; std::vector<std::pair<double, std::string>> put; double target = J.minutes * 60.;
    auto lay = [&](double stretch) { double t = LEAD; by.clear(); put.clear(); R.caps.clear(); const Turn* last = nullptr; for (auto& q : T) { if (last) t += last->i != q.i ? PAUSE_SCENE + stretch : last->who != q.who ? PAUSE_TURN : PAUSE_LINE; double d = double(clip(q).size()) / RATE; by[q.i].push_back({t, q.j}); put.push_back({t, id(q)}); captions(R.caps, q.text, t, t + d, q.who); t += d; last = &q; } R.total = t + TAIL; };
    voice(T); lay(0);
    if (target > 0 && R.total > target * 1.04) { std::map<std::pair<int, int>, double> real; for (auto& q : T) real[{q.i, q.j}] += double(clip(q).size()) / RATE + PAUSE_LINE; std::map<std::string, double> look; for (size_t i = 0; i < S.size(); ++i) for (size_t j = 0; j < S[i].say.size(); ++j) { auto it = real.find({int(i), int(j)}); look[plus(S[i].say[j].text)] = it == real.end() ? 1e6 : it->second; } J.pick = choose(S, target * 1.02, nullptr, [&](const std::string& x) { auto it = look.find(x); return it == look.end() ? 1e6 : it->second; }); T = turns(S, J.pick); voice(T); lay(0); }
    if (target > 0 && R.total < target && by.size() > 1) lay(std::min(.9, (target - R.total) / double(by.size() - 1)));
    std::vector<int> used; for (auto& q : by) used.push_back(q.first);
    for (size_t k = 0; k < used.size(); ++k) { auto& s = S[size_t(used[k])]; auto& L = by[used[k]]; Plan p{s.title, s.badge, s.badgetext, s.card, k ? R.scenes.back().t1 : 0, k + 1 == used.size() ? R.total : by[used[k + 1]][0].first - .45, {}}; std::set<int> seen; if (s.show) p.seg.push_back({p.t0, s.show});
        for (auto& q : L) if (seen.insert(q.second).second && s.say[size_t(q.second)].show) { auto v = s.say[size_t(q.second)].show; double t = q.first; if (t - .15 <= L[0].first || (!p.seg.empty() && t - .15 - p.seg.back().t < 1.2)) { double z = p.seg.empty() ? p.t0 : p.seg.back().t; if (!p.seg.empty()) p.seg.pop_back(); p.seg.push_back({z, v}); } else p.seg.push_back({t - .15, v}); } if (p.seg.empty()) p.seg.push_back({p.t0, nullptr}); R.scenes.push_back(p); }
    if (silent) return R; size_t n = size_t(R.total * RATE); R.audio.assign(n, 0.f); for (auto& q : put) { auto& a = snd[q.second]; size_t k = size_t(q.first * RATE); for (size_t i = 0; i < a.size() && k + i < n; ++i) R.audio[k + i] += a[i]; }
    if (J.music) {                                                                             // a quiet chord, quieter still under the voices
        size_t B = 480, m = n / B + 1; std::vector<double> loud(m, 0), soft(m, 0); for (size_t i = 0; i < n; ++i) if (std::fabs(R.audio[i]) > .012f) loud[i / B] = 1; auto box = [&](const std::vector<double>& v, int r, bool mx) { std::vector<double> o(v.size()); for (int i = 0; i < int(v.size()); ++i) { double s = 0; int c = 0; for (int q = std::max(0, i - r); q <= std::min(int(v.size()) - 1, i + r); ++q) { s = mx ? std::max(s, v[size_t(q)]) : s + v[size_t(q)]; ++c; } o[size_t(i)] = mx ? s : s / c; } return o; }; soft = box(box(loud, 25, true), 50, false);
        static const double F[5][2] = {{110, 0}, {164.81, 1.1}, {220, 2}, {261.63, 2.9}, {329.63, 3.7}}; const double P2 = 6.283185307179586; for (size_t i = 0; i < n; ++i) { double t = double(i) / RATE, s = 0; for (auto& f : F) s += std::sin(P2 * f[0] * t + .4 * std::sin(P2 * .07 * t + f[1])) * (.6 + .4 * std::sin(P2 * .05 * t + f[1])); double q = double(i) / double(B), e = soft[size_t(q)] + (soft[std::min(m - 1, size_t(q) + 1)] - soft[size_t(q)]) * (q - std::floor(q)); R.audio[i] += float(s / 5 * (.055 - .032 * e) * std::min(1., t / 3) * std::min(1., std::max(0., (R.total - t) / 3.5))); }
    }
    return R;
}

// ------------------------------------------------------------------------------------------------ whole frames
class Painter {
    const Job& J; const Table& T; std::map<std::string, std::unique_ptr<Canvas>> memo; std::map<std::pair<int, int>, bool> bad; double k; std::unique_ptr<Canvas> last_body, hold;
    static std::pair<const char*, Col> badge(const std::string& b) { if (b == "REAL") return {"REAL DATA", {46, 160, 90}}; if (b == "DATA") return {"LOADED DATA", {46, 160, 90}}; if (b == "SIM") return {"SIMULATED DATA", {150, 90, 200}}; if (b == "ILL") return {"ILLUSTRATION", {226, 120, 40}}; return {"THE PROGRAM", {60, 120, 200}}; }
    static void lay(Canvas& c, Canvas& im, double x, double y, double a = 1) { int W = int(im.bm->GetWidth()), H = int(im.bm->GetHeight()); Gdiplus::Rect r(int(std::lround(x * c.k)), int(std::lround(y * c.k)), W, H); if (a >= 1) { c.g->DrawImage(im.bm.get(), r, 0, 0, W, H, Gdiplus::UnitPixel); return; } Gdiplus::ColorMatrix m = {{{1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, float(a), 0}, {0, 0, 0, 0, 1}}}; Gdiplus::ImageAttributes at; at.SetColorMatrix(&m); c.g->DrawImage(im.bm.get(), r, 0, 0, W, H, Gdiplus::UnitPixel, &at); }
    Canvas& once(const std::string& key, const std::function<std::unique_ptr<Canvas>()>& f) { auto& q = memo[key]; if (!q) { if (memo.size() > 30) { auto me = std::move(q); memo.clear(); memo[key] = std::move(me); auto& z = memo[key]; z = f(); return *z; } q = f(); } return *q; }
    std::string where(int i, int j, double t, double& u, double& dt) { auto& p = T.scenes[size_t(i)]; double a = p.seg[size_t(j)].t, b = size_t(j) + 1 < p.seg.size() ? p.seg[size_t(j) + 1].t : p.t1; u = std::min(std::max((t - a) / std::max(b - a, .1), 0.), 1.); dt = t - a; auto& v = p.seg[size_t(j)].show; char s[80]; std::snprintf(s, sizeof s, "%d.%d.%lld", i, j, v ? v->key(u, dt) : 0LL); return s; }
    void body(Canvas& c, int i, int j, double t) { double u, dt; where(i, j, t, u, dt); auto& v = T.scenes[size_t(i)].seg[size_t(j)].show; if (!v || bad[{i, j}]) return; try { v->draw(c, u, dt); } catch (const std::exception& e) { bad[{i, j}] = true; std::fprintf(stderr, "picture %d.%d left out: %s\n", i + 1, j + 1, e.what()); } }
    std::string key(int i, double t) { auto& p = T.scenes[size_t(i)]; double cd = p.card ? ease((t - p.t0 - .2) / .9) : 1; if (p.card) t = std::min(t, p.t0 + 1.6); int j = 0; for (size_t q = 1; q < p.seg.size(); ++q) if (p.seg[q].t <= t) j = int(q); double u, dt, a = j ? (t - p.seg[size_t(j)].t) / .4 : 1; std::string s = where(i, j, t, u, dt); char b[60]; std::snprintf(b, sizeof b, "|%.2f|%.3f", a >= 1 ? 1. : a, cd); return s + b; }
    void plain(Canvas& c, int i, double t) {
        auto& p = T.scenes[size_t(i)]; double cd = p.card ? ease((t - p.t0 - .2) / .9) : 1; if (p.card) t = std::min(t, p.t0 + 1.6); int j = 0; for (size_t q = 1; q < p.seg.size(); ++q) if (p.seg[q].t <= t) j = int(q); double a = j ? (t - p.seg[size_t(j)].t) / .4 : 1; Canvas im(k); body(im, i, j, t); if (a < 1) { Canvas o(k); body(o, i, j - 1, p.seg[size_t(j)].t); lay(o, im, 0, 0, ease(a)); lay(c, o, BX, BY); } else lay(c, im, BX, BY);
        if (p.card) card(c, p, cd); else { Canvas& h = once("h" + std::to_string(i), [&] { return head(p); }); lay(c, h, 0, 0); }
    }
    void card(Canvas& c, const Plan& p, double cd) {
        c.rect(0, 0, W0, H0, BG, 222 * cd); double y = 400, a = 255 * cd; c.text(W0 / 2, y, J.name, c.fit(J.name, 96, 1560, true), INK, 0, true, a);
        if (p.card == 1) { c.text(W0 / 2, y + 104, J.subtitle, c.fit(J.subtitle, 46, 1700), ACC, 0, false, a); c.text(W0 / 2, y + 176, J.version + "   \xC2\xB7   Lichfield Radio Observatory", 34, INK, 0, false, a * .84); c.text(W0 / 2, y + 236, "Film made on " + today(), 30, DIM, 0, false, a); return; }
        c.text(W0 / 2, y + 92, "Lichfield Radio Observatory   \xC2\xB7   www.astronomy.me.uk", 40, ACC, 0, false, a); double Y = y + 158; std::string v = T.voices; size_t b = v.find('|'); if (b != std::string::npos) v = ": " + v.substr(0, b) + " and " + v.substr(b + 1);
        for (auto& x : {std::string("Amateur-produced BETA software: no guarantees, use at your own risk. Check results before you rely on them."), std::string("Problems and feedback: contact@astronomy.me.uk"), J.credits, "Synthesised voices" + v + "   \xC2\xB7   made with LRO Film Maker (C++) " + FILM_VERSION}) if (!x.empty()) for (auto& l : c.wrap(x, 27, 1640)) { c.text(W0 / 2, Y, l, 27, INK, 0, false, a * .84); Y += 37; }
    }
    std::unique_ptr<Canvas> head(const Plan& p) {
        std::unique_ptr<Canvas> q(new Canvas(k, W0, 108)); Canvas& c = *q; auto b = badge(p.badge); double ts = c.fit(p.badgetext, 22, 520), w = std::max(c.width(b.first, 28, true), c.width(p.badgetext, ts)) + 44, x = W0 - 36 - w, size = c.fit(p.title, 38, x - 136, true), tw = c.width(p.title, size, true); bool two = !p.badgetext.empty();
        c.rect(36, 22, 92 + tw, 92, PANEL, 255, 35); c.frame(36, 22, 92 + tw, 92, ACC, 3, 35); c.text(64, 57, p.title, size, INK, -1, true); c.rect(x, 16, W0 - 36, 98, b.second, 255, 16); c.frame(x, 16, W0 - 36, 98, {255, 255, 255}, 2, 16); c.text(x + w / 2, two ? 41 : 57, b.first, 28, {255, 255, 255}, 0, true); if (two) c.text(x + w / 2, 76, p.badgetext, ts, {255, 255, 255}); return q;
    }
public:
    std::unique_ptr<Canvas> now; std::string shown;
    Painter(const Job& j, const Table& t) : J(j), T(t), k(j.W / W0) {}
    bool frame(double t) {                                                                       // draws the frame into 'now'; false if it looks like the one before
        int i = 0; for (size_t q = 1; q < T.scenes.size(); ++q) if (T.scenes[q].t0 <= t) i = int(q); double a = i ? (t - T.scenes[size_t(i)].t0) / .45 : 1, end = ease((T.total - t) / 1.1); int cap = -1; if (J.captions) for (size_t q = 0; q < T.caps.size(); ++q) if (T.caps[q].a - .05 <= t && t < T.caps[q].b + .2) { cap = int(q); break; }
        char b[80]; std::snprintf(b, sizeof b, "|%.2f|%d|%.2f", a >= 1 ? 1. : a, cap, end); std::string s = key(i, t) + b; if (now && s == shown) return false; shown = s; now.reset(new Canvas(k, W0, H0)); if (a < 1) { plain(*now, i - 1, T.scenes[size_t(i)].t0 - .001); Canvas o(k, W0, H0); plain(o, i, t); lay(*now, o, 0, 0, ease(a)); } else plain(*now, i, t);
        if (cap >= 0) { Canvas& c = *now; auto& q = T.caps[size_t(cap)]; auto L = c.wrap(q.text, 36, 1560); double h = 46. * double(L.size()) + 22, m = 0; for (auto& l : L) m = std::max(m, c.width(l, 36)); double x = W0 / 2 - m / 2 - 34, y = 996 - h / 2; c.rect(x, y, x + m + 68, y + h, {0, 0, 0}, 200, 14); c.rect(x, y + 8, x + 7, y + h - 8, q.who == 'f' ? Col{255, 150, 185} : Col{120, 190, 255}); for (size_t z = 0; z < L.size(); ++z) c.text(W0 / 2, y + 34 + 46 * double(z), L[z], 36, {255, 255, 255}); }
        if (end < 1) now->rect(0, 0, W0, H0, BG, 255 * (1 - end)); return true;
    }
};

// ------------------------------------------------------------------------------------------------ the film file (Media Foundation; loaded when needed, because Windows N has no such parts)
class Mp4 {
    IMFSinkWriter* w = nullptr; DWORD v = 0, a = 0; int W, H; HMODULE pf, rw; typedef HRESULT(WINAPI* F0)(ULONG, DWORD); typedef HRESULT(WINAPI* F1)(IMFMediaType**); typedef HRESULT(WINAPI* F2)(IMFSample**); typedef HRESULT(WINAPI* F3)(DWORD, IMFMediaBuffer**); typedef HRESULT(WINAPI* F4)(LPCWSTR, IMFByteStream*, IMFAttributes*, IMFSinkWriter**); F1 mt; F2 ms; F3 mb; std::vector<BYTE> nv;
    template <class F> static F get(HMODULE m, const char* n) { F f = m ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(m, n))) : nullptr; if (!f) throw std::runtime_error("This Windows has no Media Foundation, which writes the film. (Editions called N need the free Media Feature Pack from Microsoft.)"); return f; }
    static void ok(HRESULT h, const char* what) { if (FAILED(h)) { char b[160]; std::snprintf(b, sizeof b, "Windows could not write the film (%s, error %08lX).", what, (unsigned long)h); throw std::runtime_error(b); } }
    static const GUID& id(int n) { static const GUID g[] = {{0x48eba18e, 0xf8c9, 0x4687, {0xbf, 0x11, 0x0a, 0x74, 0xc9, 0xf9, 0x6a, 0x8f}}, {0xf7e34c9a, 0x42e8, 0x4714, {0xb7, 0x4b, 0xcb, 0x29, 0xd7, 0x2c, 0x35, 0xe5}}, {0x20332624, 0xfb0d, 0x4d9e, {0xbd, 0x0d, 0xcb, 0xf6, 0x78, 0x6c, 0x10, 0x2e}}, {0xe2724bb8, 0xe676, 0x4806, {0xb4, 0xb2, 0xa8, 0xd6, 0xef, 0xb4, 0x4c, 0xcd}}, {0x1652c33d, 0xd6b2, 0x4012, {0xb8, 0x34, 0x72, 0x03, 0x08, 0x49, 0xa3, 0x7d}}, {0xc459a2e8, 0x3d2c, 0x4e44, {0xb1, 0x32, 0xfe, 0xe5, 0x15, 0x6c, 0x7b, 0xb0}}, {0x3e23d450, 0x2c75, 0x4d25, {0xa0, 0x0e, 0xb9, 0x16, 0x70, 0xd1, 0x23, 0x27}}, {0xc21b8ee5, 0xb956, 0x4071, {0x8d, 0xaf, 0x32, 0x5e, 0xdf, 0x5c, 0xab, 0x11}}, {0x37e48bf5, 0x645e, 0x4c5b, {0x89, 0xde, 0xad, 0xa9, 0xe2, 0x9b, 0x69, 0x6a}}, {0x5faeeae7, 0x0290, 0x4c31, {0x9e, 0x8a, 0xc5, 0x34, 0xf6, 0x8d, 0x9d, 0xba}}, {0xf2deb57f, 0x40fa, 0x4764, {0xaa, 0x33, 0xed, 0x4f, 0x2d, 0x1f, 0xf6, 0x69}}, {0x1aab75c8, 0xcfef, 0x451c, {0xab, 0x95, 0xac, 0x03, 0x4b, 0x8e, 0x17, 0x31}}, {0x322de230, 0x9eeb, 0x43bd, {0xab, 0x7a, 0xff, 0x41, 0x22, 0x51, 0x54, 0x1d}}, {0xad76a80b, 0x2d5c, 0x4e0b, {0xb3, 0x75, 0x64, 0xe5, 0x20, 0x13, 0x70, 0x36}},
        {0x73646976, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}, {0x73647561, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}, {0x34363248, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}, {0x3231564e, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}, {0x1610, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}, {1, 0, 0x10, {0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71}}}; return g[n]; }
    enum { MAJOR, SUB, BITRATE, INTER, FSIZE, FRATE, MATRIX, RANGE, ACH, ASR, ABITS, ABPS, ABLOCK, PROFILE, VIDEO, AUDIO, H264, NV12, AAC, PCM };
    void both(IMFMediaType* t) { t->SetGUID(id(MAJOR), id(VIDEO)); t->SetUINT32(id(INTER), 2); t->SetUINT64(id(FSIZE), (UINT64(W) << 32) | UINT32(H)); t->SetUINT64(id(FRATE), (UINT64(FPS) << 32) | 1); t->SetUINT32(id(MATRIX), 1); t->SetUINT32(id(RANGE), 2); }
    void snd(IMFMediaType* t, const GUID& s) { t->SetGUID(id(MAJOR), id(AUDIO)); t->SetGUID(id(SUB), s); t->SetUINT32(id(ACH), 1); t->SetUINT32(id(ASR), RATE); t->SetUINT32(id(ABITS), 16); }
    void add(DWORD st, const void* p, size_t n, LONGLONG t, LONGLONG d) { IMFMediaBuffer* b = nullptr; IMFSample* s = nullptr; ok(mb(DWORD(n), &b), "memory"); BYTE* q; b->Lock(&q, nullptr, nullptr); std::memcpy(q, p, n); b->Unlock(); b->SetCurrentLength(DWORD(n)); ok(ms(&s), "memory"); s->AddBuffer(b); s->SetSampleTime(t); s->SetSampleDuration(d); HRESULT h = w->WriteSample(st, s); s->Release(); b->Release(); ok(h, "writing"); }
public:
    Mp4(const std::wstring& path, int W_, int H_) : W(W_), H(H_), pf(LoadLibraryW(L"mfplat.dll")), rw(LoadLibraryW(L"mfreadwrite.dll")), nv(size_t(W_) * size_t(H_) * 3 / 2) {
        mt = get<F1>(pf, "MFCreateMediaType"); ms = get<F2>(pf, "MFCreateSample"); mb = get<F3>(pf, "MFCreateMemoryBuffer"); ok(get<F0>(pf, "MFStartup")(MF_VERSION, 0), "start"); ok(get<F4>(rw, "MFCreateSinkWriterFromURL")(path.c_str(), nullptr, nullptr, &w), "new file"); IMFMediaType* t = nullptr;
        ok(mt(&t), "type"); both(t); t->SetGUID(id(SUB), id(H264)); t->SetUINT32(id(BITRATE), W > 1300 ? 6000000 : 3000000); t->SetUINT32(id(PROFILE), 100); ok(w->AddStream(t, &v), "H.264"); t->Release(); ok(mt(&t), "type"); both(t); t->SetGUID(id(SUB), id(NV12)); ok(w->SetInputMediaType(v, t, nullptr), "pictures"); t->Release();
        ok(mt(&t), "type"); snd(t, id(AAC)); t->SetUINT32(id(ABPS), 16000); ok(w->AddStream(t, &a), "AAC"); t->Release(); ok(mt(&t), "type"); snd(t, id(PCM)); t->SetUINT32(id(ABLOCK), 2); t->SetUINT32(id(ABPS), RATE * 2); ok(w->SetInputMediaType(a, t, nullptr), "sound"); t->Release(); ok(w->BeginWriting(), "begin");
    }
    void picture(Gdiplus::Bitmap& b) {                                                           // colours as in HD television (BT.709), so that no player shifts them
        Gdiplus::BitmapData d; Gdiplus::Rect r(0, 0, W, H); b.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppPARGB, &d); BYTE *Y = nv.data(), *C = Y + size_t(W) * size_t(H);
        for (int y = 0; y < H; ++y) { const BYTE* p = static_cast<const BYTE*>(d.Scan0) + ptrdiff_t(y) * d.Stride; for (int x = 0; x < W; ++x, p += 4) *Y++ = BYTE((p[2] * 11966 + p[1] * 40254 + p[0] * 4064 + 1081344) >> 16); }
        for (int y = 0; y + 1 < H; y += 2) { const BYTE *p = static_cast<const BYTE*>(d.Scan0) + ptrdiff_t(y) * d.Stride, *q = p + d.Stride; for (int x = 0; x + 1 < W; x += 2, p += 8, q += 8) { int B = p[0] + p[4] + q[0] + q[4], G = p[1] + p[5] + q[1] + q[5], R = p[2] + p[6] + q[2] + q[6]; *C++ = BYTE((-6596 * R - 22189 * G + 28784 * B + 33685504) >> 18); *C++ = BYTE((28784 * R - 26145 * G - 2639 * B + 33685504) >> 18); } } b.UnlockBits(&d);
    }
    void frame(long n) { add(v, nv.data(), nv.size(), LONGLONG(n) * 10000000 / FPS, 10000000 / FPS); }
    void sound(const std::vector<float>& s, size_t from, size_t to) { std::vector<int16_t> q; for (size_t i = from; i < std::min(to, s.size()); ++i) q.push_back(int16_t(std::min(1.f, std::max(-1.f, s[i])) * 32767)); if (!q.empty()) add(a, q.data(), q.size() * 2, LONGLONG(from) * 10000000 / RATE, LONGLONG(q.size()) * 10000000 / RATE); }
    void close() { HRESULT h = w->Finalize(); w->Release(); w = nullptr; ok(h, "end"); }
    ~Mp4() { if (w) w->Release(); }
};
struct Made { std::wstring path; double seconds = 0; std::string voices; };
inline Made make_film(Job J, const Progress& tell, const Stop& stop) {
    need_gdi(); CoInitializeEx(nullptr, COINIT_MULTITHREADED); struct Co { ~Co() { CoUninitialize(); } } co; Work wk; Table T = timetable(J, wk.dir, tell, stop); long n = long(std::ceil(T.total * FPS)); std::wstring tmp = wk.dir + L"\\film.mp4"; ULONGLONG t0 = GetTickCount64();
    { Mp4 f(tmp, J.W, J.H); Painter P(J, T); for (long g = 0; g < n; ++g) { if (stop()) throw Stopped(); if (P.frame(g / double(FPS))) f.picture(*P.now->bm); f.frame(g); f.sound(T.audio, size_t(g) * RATE / FPS, size_t(g + 1) * RATE / FPS); if (g % 12 == 0) { double e = double(GetTickCount64() - t0) / 1000; std::string s = "drawing the pictures: " + std::to_string(100 * g / n) + "%"; if (g > 200 && e > 8) s += ", about " + span(std::max(5., 5 * std::round(e / double(g) * double(n - g) / 5))) + " left"; tell(15 + 82. * double(g) / double(n), s); } } tell(97, "finishing the file"); f.close(); }
    if (!MoveFileExW(tmp.c_str(), J.out.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("The film cannot be saved as " + utf8(J.out)); std::string s; int i = 0; auto z = [](double t) { char b[40]; long ms = long(t * 1000 + .5); std::snprintf(b, sizeof b, "%02ld:%02ld:%02ld,%03ld", ms / 3600000, ms / 60000 % 60, ms / 1000 % 60, ms % 1000); return std::string(b); };
    for (auto& c : T.caps) s += std::to_string(++i) + "\n" + z(c.a) + " --> " + z(c.b) + "\n" + c.text + "\n\n"; std::wstring srt = J.out; size_t dot = srt.rfind(L'.'); if (dot != std::wstring::npos && dot > srt.find_last_of(L"\\/") + 0) srt.resize(dot); put_file(srt + L".srt", s); tell(100, "finished"); return {J.out, T.total, T.voices};
}
inline CLSID png_id() { UINT n = 0, z = 0; Gdiplus::GetImageEncodersSize(&n, &z); std::vector<BYTE> b(z); auto* e = reinterpret_cast<Gdiplus::ImageCodecInfo*>(b.data()); Gdiplus::GetImageEncoders(n, z, e); for (UINT i = 0; i < n; ++i) if (!std::wcscmp(e[i].MimeType, L"image/png")) return e[i].Clsid; return CLSID{}; }
inline int sheet(Job J, const std::wstring& path, int cols = 4) {                              // for checking: every picture of the film twice (early and late) in one image, without voices
    need_gdi(); Table T = timetable(J, L"", [](double, const std::string&) {}, [] { return false; }, true); T.voices = "female|male"; std::vector<double> at; for (auto& p : T.scenes) for (size_t i = 0; i < p.seg.size(); ++i) { double a = p.seg[i].t, b = i + 1 < p.seg.size() ? p.seg[i + 1].t : p.t1; for (double q : {.35, .9}) at.push_back(std::min(a + (b - a) * q, T.total - 1.2)); }
    int w = J.W / 2, h = J.H / 2, rows = (int(at.size()) + cols - 1) / cols; Gdiplus::Bitmap im(cols * w, rows * h, PixelFormat24bppRGB); { Gdiplus::Graphics g(&im); g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic); Painter P(J, T); for (size_t i = 0; i < at.size(); ++i) { P.frame(at[i]); g.DrawImage(P.now->bm.get(), int(i) % cols * w, int(i) / cols * h, w, h); } } CLSID c = png_id(); im.Save(path.c_str(), &c, nullptr); return int(at.size());
}

// ------------------------------------------------------------------------------------------------ making it, with a window or from the command line
inline std::wstring film_name(const Pack& P, const std::string& kind) {
    wchar_t* v = nullptr; std::wstring d; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &v))) d = v; CoTaskMemFree(v); std::string n; for (char c : P.name) if (std::isalnum((unsigned char)c)) n += c; else if (!n.empty() && n.back() != '_') n += '_'; SYSTEMTIME t; GetLocalTime(&t); char b[60]; std::snprintf(b, sizeof b, "%02d%02d%02d_%02d%02d", t.wDay, t.wMonth, t.wYear % 100, t.wHour, t.wMinute); return (d.empty() ? L"" : d + L"\\") + wide(n + "_" + (kind == "both" ? "tour_and_results" : kind) + "_film_" + b + ".mp4");
}
static const char* const ABOUT = "The film is made on this computer; nothing is sent anywhere. It shows the program as it is on the screen now, with any file names that are visible.";
class Dialog {
    const Pack& P; HWND own, w = nullptr, kind[3], len, size, cap, mus, path, est, bar, msg, go, rd, op, of; HFONT f; double s; std::thread th; std::atomic<bool> halt{false}, over{true}; std::mutex m; double pct = 0; std::string text, error; Made made; bool shut = false; std::wstring done;
    int px(double v) const { return int(std::lround(v * s)); }
    HWND add(const wchar_t* c, const wchar_t* t, DWORD st, int x, int y, int cx, int cy, int id = 0, DWORD ex = 0) { HWND h = CreateWindowExW(ex, c, t, WS_CHILD | WS_VISIBLE | st, px(x), px(y), px(cx), px(cy), w, reinterpret_cast<HMENU>(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr); SendMessageW(h, WM_SETFONT, WPARAM(f), TRUE); return h; }
    std::string what() const { return SendMessageW(kind[1], BM_GETCHECK, 0, 0) == BST_CHECKED ? "results" : SendMessageW(kind[2], BM_GETCHECK, 0, 0) == BST_CHECKED ? "both" : "tour"; }
    int minutes() const { static const int L[] = {2, 5, 10, 15, 0}; int i = int(SendMessageW(len, CB_GETCURSEL, 0, 0)); return L[i < 0 ? 1 : i]; }
    std::wstring get(HWND h) const { int n = GetWindowTextLengthW(h); std::wstring t(size_t(n) + 1, 0); GetWindowTextW(h, &t[0], n + 1); t.resize(size_t(n)); return t; }
    void say(HWND h, const std::string& t) { if (get(h) != wide(t)) SetWindowTextW(h, wide(t).c_str()); }
    void tell(const std::string& t) { MessageBoxW(w, wide(t).c_str(), L"Make a film", MB_ICONINFORMATION); }
    void busy(bool on) { for (HWND h : {kind[0], kind[1], kind[2], len, size, path, rd, cap, mus}) EnableWindow(h, !on); SetWindowTextW(go, on ? L"Stop" : L"Make the film"); }
    void changed() { std::wstring p = get(path), d = p.substr(0, p.find_last_of(L"\\/") + 1), n = film_name(P, what()); SetWindowTextW(path, (d + n.substr(n.find_last_of(L"\\/") + 1)).c_str()); try { int q = minutes(); Job j = gather(P, what(), q); double e = std::round(j.est / 15) * 15; say(est, "The film will be about " + span(e) + " long" + (!q || j.est / 60 > q * .85 ? "." : ": that is all there is to say.")); } catch (const std::exception& e) { say(est, e.what()); } }
    void begin() {
        if (!over) { halt = true; say(msg, "stopping\xE2\x80\xA6"); return; } if (th.joinable()) th.join(); std::wstring p = get(path); size_t k = p.find_last_of(L"\\/"); std::wstring d = k == std::wstring::npos ? L"." : p.substr(0, k); DWORD a = GetFileAttributesW(d.c_str()); if (p.empty() || a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) { tell("The folder does not exist: " + utf8(d)); return; }
        Job j; try { j = gather(P, what(), minutes()); } catch (const std::exception& e) { tell(e.what()); return; } j.out = p; if (SendMessageW(size, CB_GETCURSEL, 0, 0) == 1) { j.W = 1920; j.H = 1080; } j.captions = SendMessageW(cap, BM_GETCHECK, 0, 0) == BST_CHECKED; j.music = SendMessageW(mus, BM_GETCHECK, 0, 0) == BST_CHECKED; halt = false; over = false; error.clear(); pct = 0; text = "preparing"; busy(true); SetTimer(w, 1, 250, nullptr);
        th = std::thread([this, j] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); try { made = make_film(j, [this](double q, const std::string& t) { std::lock_guard<std::mutex> l(m); pct = q; text = t; }, [this] { return halt.load(); }); } catch (const std::exception& e) { std::lock_guard<std::mutex> l(m); error = e.what(); } over = true; });
    }
    void tick() {
        double q; std::string t; { std::lock_guard<std::mutex> l(m); q = pct; t = text; } if (!over) { SendMessageW(bar, PBM_SETPOS, WPARAM(q), 0); if (!halt) say(msg, t); return; } KillTimer(w, 1); th.join(); busy(false);
        if (error.empty()) { done = made.path; char b[40]; std::snprintf(b, sizeof b, " (%d:%02d)", int(made.seconds) / 60, int(made.seconds) % 60); SendMessageW(bar, PBM_SETPOS, 100, 0); say(msg, "Finished: " + utf8(done) + b + (made.voices.empty() ? " - captions only, no voice was found" : "")); EnableWindow(op, TRUE); EnableWindow(of, TRUE); } else { SendMessageW(bar, PBM_SETPOS, 0, 0); if (error == "stopped") say(msg, "Stopped. No film was saved."); else { say(msg, "No film was made."); tell("The film could not be made.\n\n" + error); } }
    }
    void read() { try { std::string t = words(gather(P, what(), minutes())); swap_all(t, "\n", "\r\n"); HWND r = CreateWindowExW(WS_EX_DLGMODALFRAME, L"LroFilmWords", L"The words of the film", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, px(780), px(640), w, nullptr, GetModuleHandleW(nullptr), nullptr); HWND e = CreateWindowExW(0, L"EDIT", wide(t).c_str(), WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 0, 0, px(760), px(600), r, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr); SendMessageW(e, WM_SETFONT, WPARAM(f), TRUE); RECT q; GetClientRect(r, &q); MoveWindow(e, 0, 0, q.right, q.bottom, TRUE); } catch (const std::exception& e) { tell(e.what()); } }
    void browse() { wchar_t b[1024] = {}; std::wstring p = get(path); wcsncpy_s(b, p.c_str(), 1000); OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = w; o.lpstrFilter = L"Film (*.mp4)\0*.mp4\0"; o.lpstrFile = b; o.nMaxFile = 1024; o.lpstrDefExt = L"mp4"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR; if (GetSaveFileNameW(&o)) SetWindowTextW(path, b); }
    static LRESULT CALLBACK proc(HWND h, UINT q, WPARAM a, LPARAM b) {
        if (q == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams)); Dialog* d = reinterpret_cast<Dialog*>(GetWindowLongPtrW(h, GWLP_USERDATA)); if (!d) return DefWindowProcW(h, q, a, b);
        switch (q) { case WM_COMMAND: { int id = LOWORD(a), n = HIWORD(a); if ((id >= 10 && id <= 12 && n == BN_CLICKED) || (id == 20 && n == CBN_SELCHANGE)) d->changed(); else if (id == 30) d->begin(); else if (id == 31) d->read(); else if (id == 32) ShellExecuteW(h, L"open", d->done.c_str(), nullptr, nullptr, SW_SHOWNORMAL); else if (id == 33) ShellExecuteW(h, nullptr, L"explorer.exe", (L"/select,\"" + d->done + L"\"").c_str(), nullptr, SW_SHOWNORMAL); else if (id == 34) d->browse(); else if (id == 35 || id == IDCANCEL) SendMessageW(h, WM_CLOSE, 0, 0); return 0; }
            case WM_TIMER: d->tick(); return 0; case WM_CLOSE: d->halt = true; DestroyWindow(h); return 0; case WM_DESTROY: d->shut = true; return 0; case WM_CTLCOLORSTATIC: SetBkMode(HDC(a), TRANSPARENT); return LRESULT(GetSysColorBrush(COLOR_BTNFACE)); } return DefWindowProcW(h, q, a, b);
    }
    static LRESULT CALLBACK wproc(HWND h, UINT q, WPARAM a, LPARAM b) { if (q == WM_SIZE) { HWND e = GetDlgItem(h, 1); if (e) MoveWindow(e, 0, 0, LOWORD(b), HIWORD(b), TRUE); } return DefWindowProcW(h, q, a, b); }
public:
    Dialog(HWND o, const Pack& p) : P(p), own(o) {
        INITCOMMONCONTROLSEX ic{sizeof ic, ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS}; InitCommonControlsEx(&ic); HDC dc = GetDC(nullptr); s = GetDeviceCaps(dc, LOGPIXELSX) / 96.; ReleaseDC(nullptr, dc); f = CreateFontW(-px(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); WNDCLASSEXW c{}; c.cbSize = sizeof c; c.lpfnWndProc = proc; c.hInstance = GetModuleHandleW(nullptr); c.hCursor = LoadCursor(nullptr, IDC_ARROW); c.hbrBackground = GetSysColorBrush(COLOR_BTNFACE); c.lpszClassName = L"LroFilmAsk"; RegisterClassExW(&c); c.lpfnWndProc = wproc; c.lpszClassName = L"LroFilmWords"; RegisterClassExW(&c);
        RECT r{0, 0, px(690), px(572)}, q{}; DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; AdjustWindowRectEx(&r, st, FALSE, 0); int W = r.right - r.left, H = r.bottom - r.top; GetWindowRect(own ? own : GetDesktopWindow(), &q); w = CreateWindowExW(0, L"LroFilmAsk", (L"Make a film \x2013 " + wide(P.name)).c_str(), st, std::max(0L, (q.left + q.right - W) / 2), std::max(0L, (q.top + q.bottom - H) / 2), W, H, own, nullptr, GetModuleHandleW(nullptr), this);
        add(L"BUTTON", L"Which film?", BS_GROUPBOX, 14, 8, 662, 112); const wchar_t* K[] = {L"Tour of the program", L"Results", L"Both: the tour, then the results"}; for (int i = 0; i < 3; ++i) kind[i] = add(L"BUTTON", K[i], BS_AUTORADIOBUTTON | WS_TABSTOP | (i ? 0 : WS_GROUP), 30, 32 + 27 * i, 620, 24, 10 + i); SendMessageW(kind[0], BM_SETCHECK, BST_CHECKED, 0);
        const wchar_t* L[] = {L"Length", L"Picture", L"Voices", L"Save as"}; int y[] = {134, 200, 234, 316}; for (int i = 0; i < 4; ++i) add(L"STATIC", L[i], 0, 18, y[i] + 3, 80, 24); len = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL | WS_GROUP, 104, 132, 260, 200, 20); for (const wchar_t* t : {L"About 2 minutes", L"About 5 minutes", L"About 10 minutes", L"About 15 minutes", L"Everything there is to say"}) SendMessageW(len, CB_ADDSTRING, 0, LPARAM(t)); SendMessageW(len, CB_SETCURSEL, 1, 0); est = add(L"STATIC", L"", 0, 104, 166, 570, 24);
        size = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP, 104, 198, 260, 200, 21); for (const wchar_t* t : {L"1280 x 720 (quicker)", L"1920 x 1080 (full HD)"}) SendMessageW(size, CB_ADDSTRING, 0, LPARAM(t)); SendMessageW(size, CB_SETCURSEL, 0, 0); add(L"STATIC", L"Two synthesised voices, a woman and a man, take turns", 0, 104, 237, 570, 24); cap = add(L"BUTTON", L"Captions in the picture", BS_AUTOCHECKBOX | WS_TABSTOP, 104, 260, 400, 24, 22); mus = add(L"BUTTON", L"Quiet background music", BS_AUTOCHECKBOX | WS_TABSTOP, 104, 285, 400, 24, 23); SendMessageW(cap, BM_SETCHECK, BST_CHECKED, 0); SendMessageW(mus, BM_SETCHECK, BST_CHECKED, 0);
        path = add(L"EDIT", film_name(P, "tour").c_str(), WS_TABSTOP | ES_AUTOHSCROLL, 104, 316, 470, 26, 24, WS_EX_CLIENTEDGE); add(L"BUTTON", L"Choose\x2026", WS_TABSTOP, 582, 315, 92, 28, 34); add(L"STATIC", wide((P.hint.empty() ? "" : P.hint + " ") + ABOUT).c_str(), 0, 18, 354, 656, 64); bar = add(PROGRESS_CLASSW, L"", 0, 18, 426, 656, 18); msg = add(L"STATIC", L"", 0, 18, 452, 656, 62);
        go = add(L"BUTTON", L"Make the film", BS_DEFPUSHBUTTON | WS_TABSTOP, 18, 526, 128, 32, 30); rd = add(L"BUTTON", L"Read the words", WS_TABSTOP, 152, 526, 128, 32, 31); op = add(L"BUTTON", L"Watch it", WS_TABSTOP | WS_DISABLED, 286, 526, 110, 32, 32); of = add(L"BUTTON", L"Open the folder", WS_TABSTOP | WS_DISABLED, 402, 526, 132, 32, 33); add(L"BUTTON", L"Close", WS_TABSTOP, 564, 526, 110, 32, 35); changed(); ShowWindow(w, SW_SHOW); SetFocus(go);
    }
    HWND window() const { return w; }
    void loop() { MSG q; while (!shut) { BOOL r = GetMessageW(&q, nullptr, 0, 0); if (r <= 0) { halt = true; if (th.joinable()) th.join(); if (r == 0) PostQuitMessage(int(q.wParam)); return; } if (IsWindow(w) && IsDialogMessageW(w, &q)) continue; if (own && IsDialogMessageW(own, &q)) continue; TranslateMessage(&q); DispatchMessageW(&q); } }     // the program's own window goes on working meanwhile
    ~Dialog() { halt = true; if (th.joinable()) th.join(); if (IsWindow(w)) DestroyWindow(w); DeleteObject(f); }
};
inline void ask(HWND own, const Pack& P) { static HWND open = nullptr; if (open && IsWindow(open)) { SetForegroundWindow(open); return; } try { Dialog d(own, P); open = d.window(); d.loop(); } catch (const std::exception& e) { MessageBoxW(own, wide(std::string("The film maker did not start: ") + e.what()).c_str(), L"Make a film", MB_ICONINFORMATION); } open = nullptr; }
static const char* const HELP =
    "  --film                     opens the window \"Make a film\"\n"
    "  --film tour|results|both   makes a narrated film (.mp4) without a window: a tour of the program, its results, or both\n"
    "     --minutes 2|5|10|15|all   how long (default 5); a film never pads, so it may be shorter\n"
    "     --out film.mp4            where to save it (default: your Videos folder)\n"
    "     --size 720|1080           height of the picture (default 720)\n"
    "     --no-captions, --no-music, --words (prints the words and makes no film), --sheet pictures.png (one picture of every part)\n";
// the words of the command line, without the name of the program, as UTF-8
inline std::vector<std::string> arguments() { std::vector<std::string> o; int n = 0; wchar_t** v = CommandLineToArgvW(GetCommandLineW(), &n); for (int i = 1; i < n; ++i) o.push_back(utf8(v[i])); LocalFree(v); return o; }
inline bool wanted() { for (auto& q : arguments()) if (q == "--film") return true; return false; }
// for programs that are started from the command line. Returns false if there is no --film in the command line
inline bool command(const std::vector<std::string>& a, const Pack& P, int* code) {
    std::string kind, out, sh; int min = 5, h = 720; bool cap = true, mus = true, only = false, win = false; *code = 0;
    for (size_t i = 0; i < a.size(); ++i) { auto next = [&] { return i + 1 < a.size() ? a[++i] : std::string(); }; if (a[i] == "--film") { win = true; if (i + 1 < a.size() && a[i + 1].compare(0, 2, "--")) { kind = a[++i]; win = false; } } else if (a[i] == "--minutes") { std::string v = next(); min = v == "all" ? 0 : std::max(1, std::atoi(v.c_str())); } else if (a[i] == "--out") out = next(); else if (a[i] == "--size") h = next() == "1080" ? 1080 : 720; else if (a[i] == "--no-captions") cap = false; else if (a[i] == "--no-music") mus = false; else if (a[i] == "--words") only = true; else if (a[i] == "--sheet") sh = next(); }
    if (win) { ask(nullptr, P); return true; } if (kind.empty()) return false; if (kind != "tour" && kind != "results" && kind != "both") { std::fprintf(stderr, "--film needs tour, results or both.\n%s", HELP); *code = 2; return true; }
    try { UINT old = GetConsoleOutputCP(); SetConsoleOutputCP(CP_UTF8); struct Cp { UINT o; ~Cp() { SetConsoleOutputCP(o); } } cp{old}; Job j = gather(P, kind, min); j.H = h; j.W = h * 16 / 9; j.captions = cap; j.music = mus; if (only) std::printf("%s", words(j).c_str()); if (!sh.empty()) std::printf("%d pictures\n", sheet(j, wide(sh))); if (only || !sh.empty()) return true;
        wchar_t full[1024]; std::wstring p = out.empty() ? film_name(P, kind) : wide(out); GetFullPathNameW(p.c_str(), 1024, full, nullptr); j.out = full; std::printf("Making a film of about %s: %s\n", span(j.est).c_str(), utf8(j.out).c_str()); std::string last; Made m = make_film(j, [&](double, const std::string& t) { if (t != last) { std::printf("\r  %-70s", t.c_str()); std::fflush(stdout); last = t; } }, [] { return false; }); std::printf("\nFinished: %d:%02d%s\n", int(m.seconds) / 60, int(m.seconds) % 60, m.voices.empty() ? " (captions only: no voice was found on this computer)" : ""); }
    catch (const std::exception& e) { std::fprintf(stderr, "\nNo film was made: %s\n", e.what()); *code = 1; } return true;
}
}   // namespace lrofilm
