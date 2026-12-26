// TimeExplorer.exe - window (GUI) version of the Time Explorer program.
// The models are in te_core.h, shared with the console version (TimeExplorerCLI.exe).
//
// Build (MSYS2 UCRT64 GCC):
//   windres TimeExplorer.rc -O coff -o TimeExplorer_res.o
//   g++ -O2 -std=c++17 -static -mwindows -municode -o TimeExplorer.exe TimeExplorerGUI.cpp TimeExplorer_res.o
//       -lgdiplus -lcomctl32 -lcomdlg32 -lole32 -lshell32 -luuid
// or with Visual C++:  build_msvc.ps1
// Films: the button "Make a film...", or TimeExplorer.exe --film tour|results|both [--minutes 2|5|10|15|all] [--out film.mp4]
// Developer option: TimeExplorer.exe --shot <folder>   saves a PNG of every page and exits.
#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cwchar>
#include <cstring>
#include <map>
#include <string>
#include <vector>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

#include "te_core.h"
#include "version.h"
#include "lro_film.hpp"      // the film maker (needs nothing but Windows)

using namespace Gdiplus;
using namespace te;

namespace {

// ------------------------------------------------------------------------- look and feel
const Color BG(255, 244, 246, 249), CARD(255, 255, 255, 255), BORDER(255, 222, 226, 232);
const Color INK(255, 25, 25, 25), INK2(255, 102, 102, 102), GRIDC(255, 230, 230, 230);
const Color SIDE(255, 27, 42, 65), SIDE_HI(255, 40, 60, 90), ACCENT(255, 37, 125, 224);
const Color SER[] = {Color(255, 37, 125, 224), Color(255, 244, 114, 48), Color(255, 0, 184, 148), Color(255, 242, 166, 0),
                     Color(255, 238, 127, 172), Color(255, 0, 138, 23), Color(255, 106, 76, 226)};
const wchar_t* VNAME[] = {L"Late-Universe data only", L"Late data + CMB angle", L"Late data + CMB + Cepheid ladder"};

double g_s = 1.0;                       // DPI scale
int px(double v) { return int(std::lround(v * g_s)); }
float pf(double v) { return float(v * g_s); }

std::map<int, Font*> g_fonts;
Font* font(double size, bool bold = false) {
    int key = int(size * 10) * 2 + bold;
    auto it = g_fonts.find(key);
    if (it != g_fonts.end()) return it->second;
    Font* f = new Font(L"Segoe UI", pf(size), bold ? FontStyleBold : FontStyleRegular, UnitPixel);
    g_fonts[key] = f;
    return f;
}

std::wstring W(const char* s) { return std::wstring(s, s + std::strlen(s)); }
std::wstring fmt(const wchar_t* f, ...) {
    wchar_t b[512];
    va_list a;
    va_start(a, f);
    std::vswprintf(b, 512, f, a);
    va_end(a);
    return b;
}
// replace ASCII hyphen-minus by a true minus sign (for text made only of numbers and maths)
std::wstring mn(std::wstring s) { std::replace(s.begin(), s.end(), L'-', L'−'); return s; }
// 1,526,339 style thousands separators for large plain numbers
std::wstring thou(double x, int dec = 0) {
    std::wstring s = fmt(L"%.*f", dec, std::fabs(x)), i = s.substr(0, s.find(L'.')), f = s.substr(i.size()), o;
    for (size_t k = 0; k < i.size(); ++k) { if (k && (i.size() - k) % 3 == 0) o += L','; o += i[k]; }
    return (x < 0 ? L"−" : L"") + o + f;
}
std::wstring sup(int k) {
    static const wchar_t* d = L"⁰¹²³⁴⁵⁶⁷⁸⁹";
    std::wstring s = k < 0 ? L"⁻" : L"";
    std::wstring n = std::to_wstring(std::abs(k));
    for (wchar_t c : n) s += d[c - L'0'];
    return s;
}
// 4.237 x 10^12 with a real superscript; plain decimals for ordinary sizes.
std::wstring sci(double x, int sig = 4) {
    if (!std::isfinite(x)) return L"–";
    if (x == 0) return L"0";
    double ax = std::fabs(x);
    if (ax >= 1e-3 && ax < 1e5) {
        int dec = std::max(0, sig - 1 - int(std::floor(std::log10(ax))));
        return mn(fmt(L"%.*f", dec, x));
    }
    int e = int(std::floor(std::log10(ax)));
    double m = x / std::pow(10.0, e);
    if (std::fabs(m) >= 9.9995) { m /= 10; ++e; }
    return mn(fmt(L"%.*f", sig - 1, m)) + L" × 10" + sup(e);
}

void rrect(GraphicsPath& p, RectF r, float rad) {
    float d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    p.CloseFigure();
}
void card(Graphics& g, RectF r) {
    GraphicsPath p;
    rrect(p, r, pf(10));
    SolidBrush b(CARD);
    g.FillPath(&b, &p);
    Pen pen(BORDER, pf(1));
    g.DrawPath(&pen, &p);
}
void text(Graphics& g, const std::wstring& s, float x, float y, Font* f, Color c, int align = 0, float w = 0, float h = 0) {
    SolidBrush b(c);
    StringFormat sf;
    sf.SetAlignment(align == 0 ? StringAlignmentNear : align == 1 ? StringAlignmentCenter : StringAlignmentFar);
    if (w > 0) {
        sf.SetTrimming(StringTrimmingWord);
        g.DrawString(s.c_str(), -1, f, RectF(x, y, w, h > 0 ? h : 10000), &sf, &b);
    } else {
        if (align == 1) { RectF bb; g.MeasureString(s.c_str(), -1, f, PointF(0, 0), &bb); x -= bb.Width / 2; }
        if (align == 2) { RectF bb; g.MeasureString(s.c_str(), -1, f, PointF(0, 0), &bb); x -= bb.Width; }
        g.DrawString(s.c_str(), -1, f, PointF(x, y), &b);
    }
}
float text_h(Graphics& g, const std::wstring& s, Font* f, float w) {
    RectF bb;
    g.MeasureString(s.c_str(), -1, f, RectF(0, 0, w, 10000), nullptr, &bb);
    return bb.Height;
}

// ------------------------------------------------------------------------- charts
struct Series { std::vector<double> x, y; Color col; int dash = 0; float w = 2.2f; std::wstring name; };
struct Band { std::vector<double> x, lo, hi; Color col; };
struct Mark { double x, y; Color col; std::wstring label; bool big = false; };
struct Line { double v; std::wstring label; };
struct Chart {
    std::wstring title, xl, yl;
    bool logx = false, logy = false, legend_right = false, legend_bottom = false;
    std::vector<Series> s;
    std::vector<Band> b;
    std::vector<Mark> m;
    std::vector<Line> vl, hl;
    double x0 = NAN, x1 = NAN, y0 = NAN, y1 = NAN, shade_from = NAN;
    std::wstring shade_label;
    bool empty() const { return s.empty() && b.empty(); }
};

double tr(double v, bool lg) { return lg ? (v > 0 ? std::log10(v) : NAN) : v; }

std::vector<std::pair<double, std::wstring>> ticks(double a, double b, bool lg) {
    std::vector<std::pair<double, std::wstring>> t;
    if (!(b > a)) return t;
    if (lg) {
        int k0 = int(std::ceil(a - 1e-9)), k1 = int(std::floor(b + 1e-9));
        int n = k1 - k0 + 1, step = std::max(1, int(std::ceil(n / 7.0)));
        bool plain = k0 >= -3 && k1 <= 5;
        for (int k = k0; k <= k1; ++k) {
            if ((k - k0) % step) continue;
            std::wstring l = plain ? (k < 0 ? fmt(L"%.*f", -k, std::pow(10.0, k)) : fmt(L"%.0f", std::pow(10.0, k)))
                                   : L"10" + sup(k);
            t.push_back({double(k), l});
        }
        return t;
    }
    double raw = (b - a) / 6, mag = std::pow(10.0, std::floor(std::log10(raw))), nm = raw / mag;
    double st = (nm < 1.5 ? 1 : nm < 3 ? 2 : nm < 7 ? 5 : 10) * mag;
    int dec = std::max(0, -int(std::floor(std::log10(st) + 1e-9)));
    for (double v = std::ceil(a / st - 1e-9) * st; v <= b + st * 1e-9; v += st)
        t.push_back({v, mn(fmt(L"%.*f", dec, std::fabs(v) < st * 1e-6 ? 0.0 : v))});
    return t;
}

void polyline(Graphics& g, const std::vector<PointF>& pts, Pen& pen) {
    std::vector<PointF> seg;
    for (auto& p : pts) {
        if (std::isfinite(p.X) && std::isfinite(p.Y)) { seg.push_back(p); continue; }
        if (seg.size() > 1) g.DrawLines(&pen, seg.data(), INT(seg.size()));
        seg.clear();
    }
    if (seg.size() > 1) g.DrawLines(&pen, seg.data(), INT(seg.size()));
}

void draw_chart(Graphics& g, const Chart& c, RectF R) {
    card(g, R);
    text(g, c.title, R.X + pf(18), R.Y + pf(14), font(15, true), INK);
    RectF P(R.X + pf(78), R.Y + pf(52), R.Width - pf(78 + 26), R.Height - pf(52 + 62));
    // ranges (in transformed space)
    double xa = INFINITY, xb = -INFINITY, ya = INFINITY, yb = -INFINITY;
    auto addx = [&](double v) { v = tr(v, c.logx); if (std::isfinite(v)) { xa = std::min(xa, v); xb = std::max(xb, v); } };
    auto addy = [&](double v) { v = tr(v, c.logy); if (std::isfinite(v)) { ya = std::min(ya, v); yb = std::max(yb, v); } };
    for (auto& s : c.s) { for (double v : s.x) addx(v); for (double v : s.y) addy(v); }
    for (auto& b : c.b) { for (double v : b.x) addx(v); for (double v : b.lo) addy(v); for (double v : b.hi) addy(v); }
    for (auto& m : c.m) { addx(m.x); addy(m.y); }
    if (std::isfinite(c.x0)) xa = tr(c.x0, c.logx);
    if (std::isfinite(c.x1)) xb = tr(c.x1, c.logx);
    if (!std::isfinite(c.y0) || !std::isfinite(c.y1)) {
        double pad = (yb - ya) * 0.06;
        if (!(pad > 0)) pad = std::max(1e-9, std::fabs(yb) * 0.1);
        ya -= pad; yb += pad;
    }
    if (std::isfinite(c.y0)) ya = tr(c.y0, c.logy);
    if (std::isfinite(c.y1)) yb = tr(c.y1, c.logy);
    if (!(xb > xa) || !(yb > ya)) return;
    auto X = [&](double v) { return float(P.X + (tr(v, c.logx) - xa) / (xb - xa) * P.Width); };
    auto Y = [&](double v) { return float(P.Y + P.Height - (tr(v, c.logy) - ya) / (yb - ya) * P.Height); };
    // shaded "beyond the data" region
    if (std::isfinite(c.shade_from)) {
        float sx = std::max(P.X, X(c.shade_from));
        SolidBrush sb(Color(255, 238, 240, 244));
        g.FillRectangle(&sb, sx, P.Y, P.X + P.Width - sx, P.Height);
        text(g, c.shade_label, sx + pf(6), P.Y + pf(4), font(11), INK2);
    }
    // grid and tick labels
    Pen gp(GRIDC, pf(1));
    for (auto& t : ticks(xa, xb, c.logx)) {
        float x = float(P.X + (t.first - xa) / (xb - xa) * P.Width);
        g.DrawLine(&gp, x, P.Y, x, P.Y + P.Height);
        text(g, t.second, x, P.Y + P.Height + pf(6), font(12), INK2, 1);
    }
    for (auto& t : ticks(ya, yb, c.logy)) {
        float y = float(P.Y + P.Height - (t.first - ya) / (yb - ya) * P.Height);
        g.DrawLine(&gp, P.X, y, P.X + P.Width, y);
        text(g, t.second, P.X - pf(8), y - pf(9), font(12), INK2, 2);
    }
    Pen ax(Color(255, 150, 150, 150), pf(1));
    g.DrawLine(&ax, P.X, P.Y + P.Height, P.X + P.Width, P.Y + P.Height);
    g.DrawLine(&ax, P.X, P.Y, P.X, P.Y + P.Height);
    text(g, c.xl, P.X + P.Width / 2, P.Y + P.Height + pf(30), font(13), INK, 1);
    {
        GraphicsState st = g.Save();
        g.TranslateTransform(R.X + pf(16), P.Y + P.Height / 2);
        g.RotateTransform(-90);
        text(g, c.yl, 0, 0, font(13), INK, 1);
        g.Restore(st);
    }
    g.SetClip(P);
    for (auto& l : c.hl) {
        Pen p(Color(255, 120, 120, 120), pf(1.2));
        p.SetDashStyle(DashStyleDash);
        float y = Y(l.v);
        g.DrawLine(&p, P.X, y, P.X + P.Width, y);
        if (!l.label.empty()) text(g, l.label, P.X + P.Width - pf(6), y - pf(19), font(11), INK2, 2);
    }
    for (auto& l : c.vl) {
        Pen p(Color(255, 120, 120, 120), pf(1.2));
        p.SetDashStyle(DashStyleDot);
        float x = X(l.v);
        g.DrawLine(&p, x, P.Y, x, P.Y + P.Height);
        if (!l.label.empty()) text(g, l.label, x + pf(5), P.Y + P.Height - pf(36), font(11), INK2);
    }
    for (auto& b : c.b) {
        std::vector<PointF> pts;
        for (size_t i = 0; i < b.x.size(); ++i) pts.push_back(PointF(X(b.x[i]), Y(b.hi[i])));
        for (size_t i = b.x.size(); i-- > 0;) pts.push_back(PointF(X(b.x[i]), Y(b.lo[i])));
        SolidBrush br(Color(60, b.col.GetR(), b.col.GetG(), b.col.GetB()));
        g.FillPolygon(&br, pts.data(), INT(pts.size()));
    }
    for (auto& s : c.s) {
        Pen p(s.col, pf(s.w));
        if (s.dash == 1) p.SetDashStyle(DashStyleDash);
        if (s.dash == 2) p.SetDashStyle(DashStyleDot);
        std::vector<PointF> pts;
        for (size_t i = 0; i < s.x.size(); ++i) pts.push_back(PointF(X(s.x[i]), Y(s.y[i])));
        polyline(g, pts, p);
    }
    g.ResetClip();
    for (auto& m : c.m) {
        float x = X(m.x), y = Y(m.y), r = pf(m.big ? 6.5 : 5);
        if (!std::isfinite(x) || !std::isfinite(y) || x < P.X - 1 || x > P.X + P.Width + 1 || y < P.Y - 1 ||
            y > P.Y + P.Height + 1) continue;
        SolidBrush w(Color(255, 255, 255, 255)), b(m.col);
        g.FillEllipse(&w, x - r - pf(2), y - r - pf(2), 2 * r + pf(4), 2 * r + pf(4));
        g.FillEllipse(&b, x - r, y - r, 2 * r, 2 * r);
        if (!m.label.empty()) {
            RectF bb;
            g.MeasureString(m.label.c_str(), -1, font(12, m.big), PointF(0, 0), &bb);
            bool left = x + r + pf(6) + bb.Width > P.X + P.Width;
            float tx = left ? x - r - pf(6) - bb.Width : x + r + pf(6), ty = y - bb.Height / 2;
            ty = std::max(P.Y, std::min(ty, P.Y + P.Height - bb.Height));
            SolidBrush halo(Color(200, 255, 255, 255));
            g.FillRectangle(&halo, tx - pf(2), ty, bb.Width + pf(4), bb.Height);
            text(g, m.label, tx, ty, font(12, m.big), INK);
        }
    }
    // legend
    std::vector<const Series*> leg;
    for (auto& s : c.s) if (!s.name.empty()) leg.push_back(&s);
    if (!leg.empty()) {
        float lw = 0, lh = pf(20);
        for (auto* s : leg) { RectF bb; g.MeasureString(s->name.c_str(), -1, font(12), PointF(0, 0), &bb); lw = std::max(lw, bb.Width); }
        float W_ = lw + pf(46), H_ = lh * leg.size() + pf(10);
        float lx = c.legend_right ? P.X + P.Width - W_ - pf(8) : P.X + pf(8),
              ly = c.legend_bottom ? P.Y + P.Height - H_ - pf(8) : P.Y + pf(8);
        SolidBrush bg(Color(225, 255, 255, 255));
        Pen bp(BORDER, pf(1));
        g.FillRectangle(&bg, lx, ly, W_, H_);
        g.DrawRectangle(&bp, lx, ly, W_, H_);
        for (size_t i = 0; i < leg.size(); ++i) {
            float yy = ly + pf(5) + lh * i + lh / 2;
            Pen p(leg[i]->col, pf(leg[i]->w));
            if (leg[i]->dash == 1) p.SetDashStyle(DashStyleDash);
            if (leg[i]->dash == 2) p.SetDashStyle(DashStyleDot);
            g.DrawLine(&p, lx + pf(8), yy, lx + pf(32), yy);
            text(g, leg[i]->name, lx + pf(38), yy - pf(9), font(12), INK);
        }
    }
}

// ------------------------------------------------------------------------- pages
enum PageId { P_AGE, P_Z, P_EXP, P_CLOCK, P_KEPLER, P_BH, P_ARROW, P_ABOUT, NPAGE };
const wchar_t* NAV[NPAGE] = {L"Age of the Universe", L"Redshift explorer", L"Expansion history", L"Clocks in orbit",
                             L"Orbits (Kepler)", L"Black holes & Planck time", L"Arrow of time", L"About & self-test"};
const wchar_t* NAV_GROUP[NPAGE] = {L"COSMOLOGY WITHOUT A MODEL", nullptr, nullptr, L"LAWS OF TIME DISCOVERED",
                                   nullptr, nullptr, nullptr, L"PROGRAM"};

struct Row { std::wstring label, value, sub; bool hi = false; };
struct Field { HWND h; int x, w; std::wstring label; };
struct Page {
    std::wstring title, subtitle;
    std::vector<Field> f;
    std::vector<Row> rows;
    std::wstring note;
    Chart chart;
    bool custom_age = false;
};
Page pg[NPAGE];
int g_page = P_AGE, g_hover = -1, g_var = 1;
HWND g_hwnd, g_testbox, g_filmbtn;
HFONT g_cfont, g_mono;
Summary g_sum[3];
double g_age_rad = NAN; Range g_age_rad_r{NAN, NAN, NAN};
std::wstring g_status;

const int SIDEBAR = 240, MARGIN = 28, FIELD_Y = 122, CARD_Y = 178, CARD_W = 420;

enum { ID_VAR = 100, ID_Z = 110, ID_ZPRE, ID_QTY = 120, ID_CSV, ID_ALT = 130, ID_ALTPRE, ID_KM = 140, ID_KA, ID_KPRE,
       ID_BHM = 150, ID_BHPRE, ID_W = 160, ID_TEST = 170, ID_FILM = 180 };
// variant combos live on three pages; their ids are ID_VAR + page
HWND mk(const wchar_t* cls, DWORD style, int id, const wchar_t* t = L"") {
    HWND h = CreateWindowExW(std::wcscmp(cls, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0, cls, t,
                             WS_CHILD | WS_TABSTOP | style, 0, 0, 10, 10, g_hwnd, HMENU(INT_PTR(id)), GetModuleHandle(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, WPARAM(g_cfont), TRUE);
    return h;
}
HWND combo(int id, std::vector<std::wstring> items, int sel) {
    HWND h = mk(L"COMBOBOX", CBS_DROPDOWNLIST | WS_VSCROLL, id);
    for (auto& s : items) SendMessageW(h, CB_ADDSTRING, 0, LPARAM(s.c_str()));
    SendMessageW(h, CB_SETCURSEL, sel, 0);
    return h;
}
HWND edit(int id, const wchar_t* t) { return mk(L"EDIT", ES_AUTOHSCROLL, id, t); }
int sel(HWND h) { return int(SendMessageW(h, CB_GETCURSEL, 0, 0)); }
bool num(HWND h, double& v) {
    wchar_t b[128];
    GetWindowTextW(h, b, 128);
    wchar_t* e;
    v = std::wcstod(b, &e);
    while (*e == L' ') ++e;
    return e != b && *e == 0 && std::isfinite(v);
}
std::vector<std::wstring> var_items() { return {VNAME[0], VNAME[1], VNAME[2]}; }
std::wstring range(Range r, int prec, const wchar_t* unit = L"") {
    if (!std::isfinite(r.lo)) return L"";
    return fmt(L"10 networks, 16–84%%: %.*f – %.*f%ls", prec, r.lo, prec, r.hi, unit);
}

// ---- page contents
void compute(int p);

void build_pages() {
    auto& A = pg[P_AGE];
    A.title = L"How old is the Universe, without assuming a model?";
    A.subtitle = L"A neural network learned the expansion of the Universe directly from real observations. "
                 L"It was never given the standard model (ΛCDM).";
    A.f = {{combo(ID_VAR + P_AGE, var_items(), g_var), 0, 330, L"Data used"}};
    A.custom_age = true;

    auto& Z = pg[P_Z];
    Z.title = L"Redshift explorer";
    Z.subtitle = L"How far away is a galaxy, and how long has its light been travelling? Enter a redshift or pick an example.";
    Z.f = {{combo(ID_VAR + P_Z, var_items(), g_var), 0, 300, L"Data used"},
           {edit(ID_Z, L"14.32"), 320, 110, L"Redshift z"},
           {combo(ID_ZPRE, {L"Examples…", L"JADES-GS-z14-0 (z = 14.32)", L"GN-z11 (z = 10.6)",
                            L"Most distant quasar (z = 7.64)", L"Galaxy at z = 1", L"Edge of the supernova data (z = 2.26)",
                            L"Cosmic microwave background (z = 1089.9)"}, 0), 450, 300, L"Examples"}};

    auto& E = pg[P_EXP];
    E.title = L"Expansion history learned from the data";
    E.subtitle = L"The expansion rate H(z) as the network learned it. The band shows the spread of 10 networks, each "
                 L"fitted to a resampled copy of the data.";
    E.f = {{combo(ID_VAR + P_EXP, var_items(), g_var), 0, 300, L"Data used"},
           {combo(ID_QTY, {L"Expansion rate H(z)/(1+z)", L"Expansion rate H(z)", L"Deceleration q(z)"}, 0), 320, 250, L"Show"},
           {mk(L"BUTTON", BS_PUSHBUTTON, ID_CSV, L"Save table as CSV…"), 590, 190, L""}};

    auto& K = pg[P_CLOCK];
    K.title = L"How fast does a clock in orbit run?";
    K.subtitle = L"The network rediscovered the clock-rate law from speed and gravity. Moving clocks run slow; clocks "
                 L"higher up run fast.";
    K.f = {{edit(ID_ALT, L"20184"), 0, 150, L"Altitude above the ground (km)"},
           {combo(ID_ALTPRE, {L"Examples…", L"International Space Station (420 km)", L"GPS satellites (20,184 km)",
                              L"Geostationary orbit (35,786 km)", L"The Moon's distance (384,400 km)"}, 0), 250, 300, L"Examples"}};

    auto& O = pg[P_KEPLER];
    O.title = L"Orbital periods (Kepler's law)";
    O.subtitle = L"Kepler's third law, rediscovered by the network from 17 real orbits, from planets to stars around "
                 L"the black hole at the centre of the Milky Way.";
    O.f = {{edit(ID_KM, L"4.152e6"), 0, 150, L"Central mass (Sun = 1)"},
           {edit(ID_KA, L"1026.4"), 170, 150, L"Orbit size a (AU, Earth = 1)"},
           {combo(ID_KPRE, {L"Examples…", L"Earth around the Sun", L"Jupiter around the Sun", L"Moon around the Earth",
                            L"Star S2 around Sgr A*", L"ISS around the Earth"}, 0), 340, 280, L"Examples"}};

    auto& B = pg[P_BH];
    B.title = L"Black holes and the Planck time";
    B.subtitle = L"Three time-scales of a mass, and the invariants the network found between them: they hold for "
                 L"every mass, from the Planck mass to giant black holes.";
    B.f = {{edit(ID_BHM, L"4.152e6"), 0, 160, L"Mass (Sun = 1)"},
           {combo(ID_BHPRE, {L"Examples…", L"Planck mass", L"The Earth", L"The Sun", L"Sgr A* (Milky Way centre)",
                             L"M87* (first black-hole image)"}, 0), 180, 300, L"Examples"}};

    auto& R = pg[P_ARROW];
    R.title = L"The arrow of time";
    R.subtitle = L"Shown a short film of a molecular process, can you tell whether it runs forwards or backwards? "
                 L"The more energy is dissipated, the clearer the arrow.";
    R.f = {{edit(ID_W, L"2"), 0, 150, L"Dissipated work W (in kT)"}};

    auto& T = pg[P_ABOUT];
    T.title = L"About Time Explorer";
    T.subtitle = L"Models learned by self-teaching neural networks from scientifically validated facts about time.";
    T.f = {{mk(L"BUTTON", BS_PUSHBUTTON, ID_TEST, L"Run self-test"), 0, 160, L""}};
    g_testbox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                                0, 0, 10, 10, g_hwnd, nullptr, GetModuleHandle(nullptr), nullptr);
    SendMessageW(g_testbox, WM_SETFONT, WPARAM(g_mono), TRUE);
    g_filmbtn = mk(L"BUTTON", BS_PUSHBUTTON | WS_VISIBLE, ID_FILM, L"Make a film…");
}

std::vector<double> lin(double a, double b, int n) {
    std::vector<double> v(n);
    for (int i = 0; i < n; ++i) v[i] = a + (b - a) * i / (n - 1);
    return v;
}
std::vector<double> logsp(double a, double b, int n) {
    std::vector<double> v(n);
    for (int i = 0; i < n; ++i) v[i] = std::pow(10.0, std::log10(a) + (std::log10(b) - std::log10(a)) * i / (n - 1));
    return v;
}

void compute_age(Page& P) {
    const Summary& s = g_sum[g_var];
    P.rows = {{L"Age of the Universe", fmt(L"%.2f billion years", s.age), range(s.rage, 2), true},
              {L"Hubble constant H₀", fmt(L"%.1f km/s/Mpc", s.H0), range(s.rH0, 1)},
              {L"Time covered by the data (since z = 2.4)", fmt(L"%.2f billion years", s.tdata), range(s.rtdata, 2)},
              {L"Early-Universe exponent n, in H(z) growing as (1+z)ⁿ", g_var ? fmt(L"n = %.3f", s.n) : L"n = 1.5 (assumed)",
               g_var ? range(s.rn, 3) + L"  (matter: 1.5)" : L"not measurable without the CMB"},
              {L"Expansion started to accelerate at", fmt(L"z = %.2f", s.zt), range(s.rzt, 2)},
              {L"Deceleration today q₀", mn(fmt(L"%.3f", s.q0)), L"negative means the expansion is speeding up"}};
    P.note = L"Data: " + W(VAR_DESC[g_var]) + L".  Planck's ΛCDM fit gives 13.787 ± 0.020 billion years.";
    if (g_var == 0)
        P.note += fmt(L"  Without the CMB the first ~3 billion years are not measured: if the young Universe behaved like "
                      L"radiation instead of matter, the age would be %.2f billion years.", g_age_rad);
}

void compute_z(Page& P) {
    double z;
    P.chart = Chart();
    if (!num(P.f[1].h, z) || z < 0 || z > 1e5) {
        P.rows = {{L"Please enter a redshift between 0 and 100,000", L"", L""}};
        P.note.clear();
        return;
    }
    ZInfo r = at_z(g_var, z);
    P.rows = {{L"Light-travel time", fmt(L"%.3f billion years", r.lookback), range(r.rlookback, 3), true},
              {L"Distance to it today", fmt(L"%.2f billion light-years", r.dc), range(r.rdc, 2), true},
              {L"Distance when the light left", fmt(L"%.3f billion light-years", r.d_emit), L""},
              {L"Age of the Universe when the light left", r.age_then >= 0.01 ? fmt(L"%.3f billion years", r.age_then)
                                                                             : fmt(L"%.0f thousand years", r.age_then * 1e6), L""},
              {L"Expansion rate then, H(z)", thou(r.H, r.H < 1e4 ? 1 : 0) + L" km/s/Mpc", L""},
              {L"Deceleration then, q(z)", mn(fmt(L"%.3f", r.q)), r.q < 0 ? L"accelerating" : L"slowing down"}};
    P.note = L"The light travelled for " + fmt(L"%.2f", r.lookback) + L" billion years, but space kept stretching "
             L"behind it, so the source is now " + fmt(L"%.1f", r.dc) + L" billion light-years away. Nothing moved faster "
             L"than light.";
    if (z > ZMAX) P.note += L"  Beyond z = 2.4 there are no supernova, BAO or chronometer data: the network's learned "
                            L"early-Universe law is used.";
    Chart& c = P.chart;
    c.title = L"Three meanings of “distance”";
    c.yl = L"Billions of light-years";
    double xmax = z <= 15 ? 20 : std::pow(10.0, std::ceil(std::log10(z * 2)));
    bool lg = z > 15;
    History h = history(net_for(g_var), xmax, 700);
    std::vector<double> emit(h.z.size());
    for (size_t i = 0; i < h.z.size(); ++i) emit[i] = h.dc[i] / (1 + h.z[i]);
    if (lg) { h.z.erase(h.z.begin()); h.dc.erase(h.dc.begin()); h.lookback.erase(h.lookback.begin()); emit.erase(emit.begin()); }
    c.s.push_back({h.z, h.dc, SER[1], 1, 2.4f, L"Distance today"});
    c.s.push_back({h.z, h.lookback, SER[0], 0, 2.4f, L"Light-travel distance"});
    c.s.push_back({h.z, emit, SER[2], 0, 2.4f, L"Distance when the light left"});
    c.logx = lg;
    c.xl = L"Redshift z";
    c.x0 = lg ? 0.01 : 0; c.x1 = xmax; c.y0 = 0;
    c.y1 = std::ceil((h.dc.back() + 2) / 5) * 5;
    c.vl.push_back({z, L""});
    c.m = {{z, r.dc, SER[1], fmt(L"%.1f", r.dc)}, {z, r.lookback, SER[0], fmt(L"%.2f", r.lookback)},
           {z, r.d_emit, SER[2], fmt(L"%.2f", r.d_emit)}};
    c.legend_right = z < 8;
    if (c.legend_right && !lg) c.legend_right = false;
}

// q(z) for a tabulated ensemble member: a wider central difference (kept inside 0..2.4) so that the
// piecewise-linear table does not add noise. q = (1+z) dlnE/dz - 1.
double q_member(const Member& m, double z) {
    double a = std::max(0.0, z - 0.08), b = std::min(ZMAX, z + 0.08);
    return (1 + z) * (std::log(m.E(b)) - std::log(m.E(a))) / (b - a) - 1;
}
double q_member(const Net& n, double z) { return q_of(n, z); }

void compute_exp(Page& P) {
    int q = sel(P.f[1].h);
    const Summary& s = g_sum[g_var];
    Net n = net_for(g_var);
    P.rows = {{L"Hubble constant today, H₀", fmt(L"%.1f km/s/Mpc", s.H0), range(s.rH0, 1), true},
              {L"Expansion rate at z = 1", fmt(L"%.1f km/s/Mpc", n.H0 * n.E(1.0)), L""},
              {L"Expansion rate at z = 2.33", fmt(L"%.1f km/s/Mpc", n.H0 * n.E(2.33)), L"the most distant BAO measurement"},
              {L"Acceleration began at", fmt(L"z = %.2f", s.zt), range(s.rzt, 2)},
              {L"Deceleration today q₀", mn(fmt(L"%.3f", s.q0)), L"negative means the expansion is speeding up"}};
    if (!g_status.empty()) P.rows.push_back({L"Table saved", g_status, L""});
    P.note = L"H(z)/(1+z) falls while the expansion slows down and rises once it speeds up. The minimum is where "
             L"acceleration began, found without assuming dark energy.";
    Chart& c = P.chart;
    c = Chart();
    c.title = q == 0 ? L"Expansion rate divided by (1+z)" : q == 1 ? L"Expansion rate" : L"Deceleration parameter";
    c.xl = L"Redshift z";
    c.yl = q == 0 ? L"H(z)/(1+z)  (km/s/Mpc)" : q == 1 ? L"H(z)  (km/s/Mpc)" : L"q(z)   (below 0 = accelerating)";
    auto zs = lin(0, q == 2 ? ZMAX - 0.01 : ZMAX, 241);   // q needs a derivative: stay just inside the data
    auto val = [&](auto& m, double z, double hq) {
        (void)hq;
        return q == 0 ? m.H0 * m.E(z) / (1 + z) : q == 1 ? m.H0 * m.E(z) : q_member(m, z);
    };
    auto mem = members_for(g_var);
    Band b{zs, {}, {}, SER[g_var]};
    for (double z : zs) {
        std::vector<double> v;
        for (auto& m : mem) v.push_back(val(m, z, 0.02));
        Range r = pct(v);
        b.lo.push_back(r.lo); b.hi.push_back(r.hi);
    }
    c.b.push_back(b);
    for (int v = 0; v < NVAR; ++v) {
        if (v == g_var) continue;
        Net o = net_for(v);
        std::vector<double> y;
        for (double z : zs) y.push_back(val(o, z, 1e-4));
        c.s.push_back({zs, y, SER[v], v == 0 ? 2 : 1, 1.6f, VNAME[v]});
    }
    std::vector<double> y;
    for (double z : zs) y.push_back(val(n, z, 1e-4));
    c.s.push_back({zs, y, SER[g_var], 0, 2.8f, VNAME[g_var]});
    if (q == 2) c.hl.push_back({0, L"slowing down above, speeding up below"});
    if (std::isfinite(s.zt) && q != 1) c.vl.push_back({s.zt, fmt(L"acceleration begins, z = %.2f", s.zt)});
    c.x0 = 0; c.x1 = ZMAX;
    c.legend_right = q != 1;
    if (q == 2) c.legend_right = true;
}

void compute_clock(Page& P) {
    double alt;
    P.chart = Chart();
    if (!num(P.f[0].h, alt) || alt < 0 || alt > 1e7) {
        P.rows = {{L"Please enter an altitude of 0 km or more", L"", L""}};
        P.note.clear();
        return;
    }
    ClockGain g = clock_gain(alt);
    P.rows = {{L"An orbiting clock gains, per day", mn(fmt(L"%+.2f microseconds", g.total)), L"against a clock on the equator", true},
              {L"…because it is higher up (gravity)", mn(fmt(L"%+.2f microseconds", g.from_gravity)), L"clocks higher up run faster"},
              {L"…because it moves fast (speed)", mn(fmt(L"%+.2f microseconds", g.from_speed)), L"moving clocks run slower"},
              {L"Orbital speed", fmt(L"%.2f km/s", g.speed / 1e3), L""},
              {L"Time for one orbit", g.period_h < 48 ? fmt(L"%.2f hours", g.period_h) : fmt(L"%.1f days", g.period_h / 24), L""}};
    P.note = L"Law learned by the network: (dτ/dt)² = " +
             mn(fmt(L"%.3f %+.3f", DIL_XI[0], DIL_XI[1])) + L" v²/c² " + mn(fmt(L"%+.3f", DIL_XI[2])) +
             L" GM/(rc²); exact values 1, −1, −2. GPS satellites gain about 38.6 microseconds per day, a "
             L"correction GPS must make to work.";
    Chart& c = P.chart;
    c.title = L"Clock gain against altitude";
    c.xl = L"Altitude (km)";
    c.yl = L"Microseconds gained per day";
    c.logx = true;
    auto xs = logsp(100, 1e6, 300);
    std::vector<double> t, sp, gr;
    for (double x : xs) { ClockGain k = clock_gain(x); t.push_back(k.total); sp.push_back(k.from_speed); gr.push_back(k.from_gravity); }
    c.s.push_back({xs, gr, SER[2], 1, 1.8f, L"From gravity"});
    c.s.push_back({xs, sp, SER[1], 1, 1.8f, L"From speed"});
    c.s.push_back({xs, t, SER[0], 0, 2.8f, L"Total"});
    c.hl.push_back({0, L""});
    for (auto& e : std::vector<std::pair<double, const wchar_t*>>{{420, L"ISS"}, {20184, L"GPS"}, {35786, L"Geostationary"}})
        c.m.push_back({e.first, clock_gain(e.first).total, Color(255, 120, 120, 120), e.second});
    if (alt >= 100) c.m.push_back({alt, g.total, SER[0], mn(fmt(L"%+.1f µs/day", g.total)), true});
    c.x0 = 100; c.x1 = 1e6;
    c.legend_right = c.legend_bottom = true;
}

void compute_kepler(Page& P) {
    double m, a;
    P.chart = Chart();
    if (!num(P.f[0].h, m) || !num(P.f[1].h, a) || m <= 0 || a <= 0) {
        P.rows = {{L"Please enter a mass and an orbit size greater than 0", L"", L""}};
        P.note.clear();
        return;
    }
    double T = kepler_period_s(m, a), v = 2 * PI * a * AU / T;
    std::wstring best = T < 2 * DAY ? fmt(L"%.3f hours", T / 3600) : T < 2 * YEAR ? fmt(L"%.3f days", T / DAY)
                                                                        : fmt(L"%.3f years", T / YEAR);
    P.rows = {{L"Orbital period", best, L"", true},
              {L"In days", T / DAY < 1e9 ? thou(T / DAY, 1) : sci(T / DAY, 5), L""},
              {L"In years", sci(T / YEAR, 5), L""},
              {L"Average orbital speed", fmt(L"%.2f km/s", v / 1e3), v > 0.01 * C ? fmt(L"%.1f%% of the speed of light", 100 * v / C) : L""}};
    P.note = L"Law learned by the network: T = 2π √(a³/GM). The period depends only on the orbit size and "
             L"the central mass. The star S2 orbits the Milky Way's black hole in about 16 years.";
    Chart& c = P.chart;
    c.title = L"Period against orbit size, for this central mass";
    c.xl = L"Orbit size a (AU)";
    c.yl = L"Period (years)";
    c.logx = c.logy = true;
    auto xs = logsp(a / 100, a * 100, 100);
    std::vector<double> ys;
    for (double x : xs) ys.push_back(kepler_period_s(m, x) / YEAR);
    c.s.push_back({xs, ys, SER[0], 0, 2.6f, L""});
    c.m.push_back({a, T / YEAR, SER[1], best, true});
}

void compute_bh(Page& P) {
    double m;
    P.chart = Chart();
    if (!num(P.f[0].h, m) || m <= 0) {
        P.rows = {{L"Please enter a mass greater than 0", L"", L""}};
        P.note.clear();
        return;
    }
    BHScales b = black_hole_scales(m);
    P.rows = {{L"Light-crossing time of its horizon, tₛ", sci(b.ts) + L" s", L"2GM/c³"},
              {L"Quantum speed limit, t_QSL", sci(b.tq) + L" s", L"πħ/(2Mc²): the fastest it can change"},
              {L"Hawking evaporation time", sci(b.te) + L" s", L"= " + sci(b.te / YEAR) + L" years (untested theory)"},
              {L"Invariant tₛ × t_QSL / t_P²", fmt(L"%.10f", b.inv1), L"= π for every mass", true},
              {L"Invariant t_evap × t_QSL³ / t_P⁴", fmt(L"%.6f", b.inv2), L"= 640 π⁴ for every mass", true}};
    P.note = L"t_P = 5.39 × 10⁻⁴⁴ s is the Planck time. The two invariants were found by the network's "
             L"search: products of time-scales that do not change with mass.";
    Chart& c = P.chart;
    c.title = L"Time-scales of a mass";
    c.xl = L"Mass (Sun = 1)";
    c.yl = L"Time (seconds)";
    c.logx = c.logy = true;
    auto xs = logsp(1e-39, 1e11, 120);
    std::vector<double> a1, a2, a3;
    for (double x : xs) { BHScales k = black_hole_scales(x); a1.push_back(k.ts); a2.push_back(k.tq); a3.push_back(k.te); }
    c.s.push_back({xs, a3, SER[3], 0, 2.4f, L"Evaporation time"});
    c.s.push_back({xs, a1, SER[0], 0, 2.4f, L"Horizon crossing tₛ"});
    c.s.push_back({xs, a2, SER[2], 0, 2.4f, L"Quantum speed limit"});
    c.hl.push_back({T_P, L"Planck time"});
    c.hl.push_back({PLANCK_AGE * 1e9 * YEAR, L"Age of the Universe"});
    c.vl.push_back({m, L""});
    if (m >= 1e-39 && m <= 1e11) {
        c.m.push_back({m, b.ts, SER[0], L""});
        c.m.push_back({m, b.tq, SER[2], L""});
        c.m.push_back({m, b.te, SER[3], L""});
    }
    c.x0 = 1e-39; c.x1 = 1e11; c.y0 = 1e-100; c.y1 = 1e120;
}

void compute_arrow(Page& P) {
    double w;
    P.chart = Chart();
    if (!num(P.f[0].h, w) || w < 0 || w > 1e4) {
        P.rows = {{L"Please enter a dissipated work of 0 or more", L"", L""}};
        P.note.clear();
        return;
    }
    double pn = arrow_network(w), pt = arrow_theory(w);
    P.rows = {{L"Chance of guessing the direction correctly", fmt(L"%.1f%%", 100 * pn), L"network's learned rule", true},
              {L"Theory (Crooks relation)", fmt(L"%.1f%%", 100 * pt), L"P = 1/(1+e^−W/kT)"},
              {L"Difference", mn(fmt(L"%+.1f percentage points", 100 * (pn - pt))), L""}};
    P.note = L"Rule learned by the network: ln(P_forward/P_backward) = " + mn(fmt(L"%.3f W/kT %+.3f", ARROW_SLOPE, ARROW_ICPT)) +
             L". The theory says the log-odds equal W/kT exactly. At W = 0 the film could run either way: no arrow of time.";
    Chart& c = P.chart;
    c.title = L"Can you tell which way the film runs?";
    c.xl = L"Dissipated work W (in units of kT)";
    c.yl = L"Probability of guessing correctly";
    double xm = std::max(8.0, w * 1.2);
    auto xs = lin(0, xm, 200);
    std::vector<double> a, b;
    for (double x : xs) { a.push_back(arrow_network(x)); b.push_back(arrow_theory(x)); }
    c.s.push_back({xs, b, Color(255, 25, 25, 25), 2, 2.0f, L"Theory"});
    c.s.push_back({xs, a, SER[0], 0, 2.8f, L"Learned by the network"});
    c.m.push_back({w, pn, SER[0], fmt(L"%.1f%%", 100 * pn), true});
    c.x0 = 0; c.x1 = xm; c.y0 = 0.4; c.y1 = 1.02;
    c.legend_right = true;
}

void compute_about(Page& P) {
    P.rows = {{L"Version", W(TE_VERSION), L""},
              {L"Status", L"Experimental", L"a machine-learning research tool, not a reference"},
              {L"Cosmology data", L"1,580 supernovae, 13 BAO, 15 H(z)", L"Pantheon+, DESI DR2, cosmic chronometers, Planck CMB angle"},
              {L"Networks", L"3 best fits + 30 ensemble members", L"compiled in; no internet or other files needed"}};
    P.note = L"Experimental: these are neural networks that taught themselves from data. Their results are "
             L"approximations, can be wrong, and are not an authoritative account of what is known about time; "
             L"check anything important against established physics. "
             L"The self-test recomputes reference values from the original Python/PyTorch models and checks that this "
             L"program reproduces them. A console version, TimeExplorerCLI.exe, offers the same calculations from the "
             L"command line.";
}

void compute(int p) {
    Page& P = pg[p];
    switch (p) {
        case P_AGE: compute_age(P); break;
        case P_Z: compute_z(P); break;
        case P_EXP: compute_exp(P); break;
        case P_CLOCK: compute_clock(P); break;
        case P_KEPLER: compute_kepler(P); break;
        case P_BH: compute_bh(P); break;
        case P_ARROW: compute_arrow(P); break;
        case P_ABOUT: compute_about(P); break;
    }
}

// custom chart: the age from each data combination
void draw_age(Graphics& g, RectF R) {
    card(g, R);
    text(g, L"Age of the Universe from each data combination", R.X + pf(18), R.Y + pf(14), font(15, true), INK);
    RectF P(R.X + pf(200), R.Y + pf(60), R.Width - pf(200 + 40), R.Height - pf(60 + 70));
    double xa = 12.0, xb = 15.0;
    auto X = [&](double v) { return float(P.X + (v - xa) / (xb - xa) * P.Width); };
    struct It { std::wstring name, sub; double best; Range r; Color col; bool on; };
    std::vector<It> it = {
        {VNAME[0], L"early Universe like matter", g_sum[0].age, g_sum[0].rage, SER[0], g_var == 0},
        {VNAME[0], L"early Universe like radiation", g_age_rad, g_age_rad_r, Color(255, 140, 160, 190), g_var == 0},
        {VNAME[1], L"early law learned from the CMB", g_sum[1].age, g_sum[1].rage, SER[1], g_var == 1},
        {VNAME[2], L"early law learned from the CMB", g_sum[2].age, g_sum[2].rage, SER[2], g_var == 2}};
    float rh = P.Height / it.size();
    for (size_t i = 0; i < it.size(); ++i)
        if (it[i].on) {
            SolidBrush hb(Color(255, 236, 243, 252));
            g.FillRectangle(&hb, R.X + pf(1), P.Y + rh * i + pf(2), R.Width - pf(2), rh - pf(4));
        }
    Pen gp(GRIDC, pf(1));
    for (auto& t : ticks(xa, xb, false)) {
        float x = X(t.first);
        g.DrawLine(&gp, x, P.Y, x, P.Y + P.Height);
        text(g, t.second, x, P.Y + P.Height + pf(6), font(12), INK2, 1);
    }
    text(g, L"Billion years", P.X + P.Width / 2, P.Y + P.Height + pf(30), font(13), INK, 1);
    SolidBrush pb(Color(255, 225, 228, 234));
    g.FillRectangle(&pb, X(PLANCK_AGE - PLANCK_AGE_ERR) - pf(1), P.Y, X(PLANCK_AGE + PLANCK_AGE_ERR) - X(PLANCK_AGE - PLANCK_AGE_ERR) + pf(2), P.Height);
    Pen pl(Color(255, 60, 60, 60), pf(1.4));
    pl.SetDashStyle(DashStyleDash);
    g.DrawLine(&pl, X(PLANCK_AGE), P.Y, X(PLANCK_AGE), P.Y + P.Height);
    text(g, L"Planck ΛCDM 13.79", X(PLANCK_AGE) + pf(5), P.Y - pf(20), font(11), INK2);
    for (size_t i = 0; i < it.size(); ++i) {
        float y = P.Y + rh * (i + 0.5f);
        text(g, it[i].name, R.X + pf(18), y - pf(18), font(12, it[i].on), INK);
        text(g, it[i].sub, R.X + pf(18), y + pf(1), font(11), INK2);
        Pen ip(it[i].col, pf(3.5));
        ip.SetStartCap(LineCapRound); ip.SetEndCap(LineCapRound);
        g.DrawLine(&ip, X(it[i].r.lo), y, X(it[i].r.hi), y);
        float r = pf(7);
        SolidBrush w(Color(255, 255, 255, 255)), b(it[i].col);
        g.FillEllipse(&w, X(it[i].best) - r - pf(2), y - r - pf(2), 2 * r + pf(4), 2 * r + pf(4));
        g.FillEllipse(&b, X(it[i].best) - r, y - r, 2 * r, 2 * r);
        {
            std::wstring lab = fmt(L"%.2f", it[i].best);
            RectF bb;
            g.MeasureString(lab.c_str(), -1, font(13, true), PointF(0, 0), &bb);
            SolidBrush halo(Color(230, 255, 255, 255));
            g.FillRectangle(&halo, X(it[i].r.hi) + pf(8), y - pf(10), bb.Width + pf(2), bb.Height);
            text(g, lab, X(it[i].r.hi) + pf(9), y - pf(10), font(13, true), INK);
        }
    }
    text(g, L"Dot: network fitted to the real data. Bar: 16–84% range of 10 networks fitted to resampled data.",
         R.X + pf(18), R.Y + R.Height - pf(26), font(11), INK2);
}

// ------------------------------------------------------------------------- painting and layout
RectF content_rect() {
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    return RectF(pf(SIDEBAR), 0, float(rc.right) - pf(SIDEBAR), float(rc.bottom));
}
RectF chart_rect() {
    RectF C = content_rect();
    float x = C.X + pf(MARGIN + CARD_W + 20);
    return RectF(x, pf(CARD_Y), C.X + C.Width - pf(MARGIN) - x, C.Height - pf(CARD_Y + MARGIN));
}
int nav_hit(int x, int y) {
    if (x >= px(SIDEBAR)) return -1;
    int yy = px(110);
    for (int i = 0; i < NPAGE; ++i) {
        if (NAV_GROUP[i]) yy += px(34);
        if (y >= yy && y < yy + px(40)) return i;
        yy += px(40);
    }
    return -1;
}

void paint(HDC hdc) {
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    if (rc.right <= 0 || rc.bottom <= 0) return;
    Bitmap bmp(rc.right, rc.bottom);
    Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.Clear(BG);
    // sidebar
    SolidBrush sb(SIDE);
    g.FillRectangle(&sb, 0.f, 0.f, pf(SIDEBAR), float(rc.bottom));
    text(g, L"TIME EXPLORER", pf(24), pf(28), font(19, true), Color(255, 255, 255, 255));
    text(g, L"what neural networks learned about time", pf(24), pf(58), font(11.5), Color(255, 170, 185, 205));
    int yy = px(110);
    for (int i = 0; i < NPAGE; ++i) {
        if (NAV_GROUP[i]) {
            text(g, NAV_GROUP[i], pf(24), float(yy + px(12)), font(10.5, true), Color(255, 120, 140, 170));
            yy += px(34);
        }
        if (i == g_page || i == g_hover) {
            SolidBrush hb(i == g_page ? SIDE_HI : Color(255, 33, 50, 76));
            g.FillRectangle(&hb, 0.f, float(yy), pf(SIDEBAR), pf(40));
        }
        if (i == g_page) {
            SolidBrush ab(ACCENT);
            g.FillRectangle(&ab, 0.f, float(yy), pf(4), pf(40));
        }
        text(g, NAV[i], pf(24), float(yy) + pf(10), font(14, i == g_page),
             i == g_page ? Color(255, 255, 255, 255) : Color(255, 200, 210, 225));
        yy += px(40);
    }
    text(g, std::wstring(L"Version ") + W(TE_VERSION), pf(24), float(rc.bottom) - pf(34), font(11), Color(255, 150, 165, 190));
    // header
    Page& P = pg[g_page];
    RectF C = content_rect();
    float x0 = C.X + pf(MARGIN), cw = C.Width - pf(2 * MARGIN);
    text(g, P.title, x0, pf(22), font(23, true), INK);
    text(g, P.subtitle, x0, pf(60), font(13), INK2, 0, cw, pf(44));
    for (auto& f : P.f)
        if (!f.label.empty()) text(g, f.label, x0 + pf(f.x), pf(FIELD_Y - 21), font(12), INK2);
    // result card
    float cy = pf(CARD_Y), ch = 0;
    std::vector<float> rhs;
    for (auto& r : P.rows) rhs.push_back(r.sub.empty() ? pf(56) : pf(72));
    for (float h : rhs) ch += h;
    float nh = P.note.empty() ? 0 : text_h(g, P.note, font(12), pf(CARD_W - 36)) + pf(18);
    RectF RC(x0, cy, pf(CARD_W), ch + pf(20) + nh);
    if (!P.rows.empty()) {
        card(g, RC);
        float y = cy + pf(12);
        for (size_t i = 0; i < P.rows.size(); ++i) {
            auto& r = P.rows[i];
            if (r.hi) {
                SolidBrush hb(Color(255, 236, 243, 252));
                g.FillRectangle(&hb, RC.X + pf(1), y - pf(4), RC.Width - pf(2), rhs[i] - pf(2));
                SolidBrush ab(ACCENT);
                g.FillRectangle(&ab, RC.X + pf(1), y - pf(4), pf(3), rhs[i] - pf(2));
            }
            text(g, r.label, RC.X + pf(18), y, font(12), INK2);
            text(g, r.value, RC.X + pf(18), y + pf(17), font(r.hi ? 19 : 17, true), INK);
            if (!r.sub.empty()) text(g, r.sub, RC.X + pf(18), y + pf(44), font(11.5), INK2);
            y += rhs[i];
            if (i + 1 < P.rows.size()) {
                Pen sp(Color(255, 238, 240, 243), pf(1));
                g.DrawLine(&sp, RC.X + pf(18), y - pf(6), RC.X + RC.Width - pf(18), y - pf(6));
            }
        }
        if (nh > 0) text(g, P.note, RC.X + pf(18), y + pf(4), font(12), INK2, 0, pf(CARD_W - 36));
    }
    // chart
    RectF CR = chart_rect();
    if (g_page != P_ABOUT && CR.Width > pf(200) && CR.Height > pf(150)) {
        if (P.custom_age) draw_age(g, CR);
        else if (!P.chart.empty()) draw_chart(g, P.chart, CR);
        else card(g, CR);
    }
    Graphics(hdc).DrawImage(&bmp, 0, 0);
}

void layout() {
    RectF C = content_rect();
    for (int p = 0; p < NPAGE; ++p)
        for (auto& f : pg[p].f) {
            bool isc = false;
            wchar_t cls[32];
            GetClassNameW(f.h, cls, 32);
            isc = !std::wcscmp(cls, L"ComboBox");
            int h = isc ? px(300) : px(30);
            SetWindowPos(f.h, nullptr, int(C.X) + px(MARGIN + f.x), px(FIELD_Y), px(f.w), h, SWP_NOZORDER | SWP_NOACTIVATE);
            ShowWindow(f.h, p == g_page ? SW_SHOW : SW_HIDE);
        }
    RectF R = chart_rect();
    SetWindowPos(g_testbox, nullptr, int(R.X), int(R.Y), int(R.Width), int(R.Height), SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(g_testbox, g_page == P_ABOUT ? SW_SHOW : SW_HIDE);
    RECT rc;
    GetClientRect(g_hwnd, &rc);
    SetWindowPos(g_filmbtn, nullptr, px(24), rc.bottom - px(76), px(SIDEBAR - 48), px(32), SWP_NOZORDER | SWP_NOACTIVATE);
}

void show_page(int p) {
    g_page = p;
    g_status.clear();
    for (int q : {P_AGE, P_Z, P_EXP}) SendMessageW(pg[q].f[0].h, CB_SETCURSEL, g_var, 0);
    compute(p);
    layout();
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

std::string g_testout;
void gui_printf(const char* f, ...) {
    char b[1024];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof b, f, a);
    va_end(a);
    g_testout += b;
}
#define TE_PRINTF gui_printf
int selftest() {
    int bad = 0;
#include "selftest_data.h"
    return bad;
}
#undef TE_PRINTF

void run_selftest() {
    g_testout.clear();
    int bad = selftest();
    std::wstring s = bad ? fmt(L"SELF-TEST FAILED: %d value(s) differ.\r\n\r\n", bad)
                         : L"Self-test passed: every value matches the original Python model.\r\n\r\n";
    for (char c : g_testout) { if (c == '\n') s += L'\r'; s += wchar_t(c); }
    SetWindowTextW(g_testbox, s.c_str());
    pg[P_ABOUT].rows.push_back({L"Self-test", bad ? L"FAILED" : L"Passed", fmt(L"%d checks", int(std::count(g_testout.begin(), g_testout.end(), '\n'))), true});
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void save_csv() {
    wchar_t file[MAX_PATH];
    std::wstring def = std::wstring(L"expansion_history_") + W(VAR_NAME[g_var]) + L".csv";
    std::replace(def.begin(), def.end(), L'+', L'_');
    wcsncpy(file, def.c_str(), MAX_PATH);
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o;
    o.hwndOwner = g_hwnd;
    o.lpstrFilter = L"CSV table (*.csv)\0*.csv\0All files\0*.*\0";
    o.lpstrFile = file;
    o.nMaxFile = MAX_PATH;
    o.lpstrDefExt = L"csv";
    o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&o)) return;
    FILE* f = _wfopen(file, L"w");
    if (!f) { MessageBoxW(g_hwnd, L"Could not write that file.", L"Time Explorer", MB_ICONWARNING); return; }
    write_csv(f, g_var);
    fclose(f);
    std::wstring name = file;
    g_status = name.substr(name.find_last_of(L"\\/") + 1);
    compute(P_EXP);
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

void preset(int id, int i) {
    if (i <= 0) return;
    switch (id) {
        case ID_ZPRE: { const wchar_t* v[] = {L"", L"14.32", L"10.6", L"7.64", L"1", L"2.26", L"1089.9"}; SetWindowTextW(pg[P_Z].f[1].h, v[i]); break; }
        case ID_ALTPRE: { const wchar_t* v[] = {L"", L"420", L"20184", L"35786", L"384400"}; SetWindowTextW(pg[P_CLOCK].f[0].h, v[i]); break; }
        case ID_KPRE: {
            const wchar_t* m[] = {L"", L"1", L"1", L"3.0035e-6", L"4.152e6", L"3.0035e-6"};
            const wchar_t* a[] = {L"", L"1", L"5.2038", L"0.0025696", L"1026.4", L"4.5426e-5"};
            SetWindowTextW(pg[P_KEPLER].f[0].h, m[i]); SetWindowTextW(pg[P_KEPLER].f[1].h, a[i]); break; }
        case ID_BHPRE: { const wchar_t* v[] = {L"", L"1.0944e-38", L"3.0035e-6", L"1", L"4.152e6", L"6.5e9"}; SetWindowTextW(pg[P_BH].f[0].h, v[i]); break; }
    }
}

#include "te_film.h"

LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            paint(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_SIZE: layout(); InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_GETMINMAXINFO: {
            auto* m = reinterpret_cast<MINMAXINFO*>(lp);
            m->ptMinTrackSize = {px(1080), px(700)};
            return 0;
        }
        case WM_MOUSEMOVE: {
            int hit = nav_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (hit != g_hover) {
                g_hover = hit;
                RECT r{0, 0, px(SIDEBAR), 4000};
                InvalidateRect(h, &r, FALSE);
                TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
                TrackMouseEvent(&t);
            }
            return 0;
        }
        case WM_MOUSELEAVE: g_hover = -1; InvalidateRect(h, nullptr, FALSE); return 0;
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                POINT p;
                GetCursorPos(&p);
                ScreenToClient(h, &p);
                if (nav_hit(p.x, p.y) >= 0) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
            }
            break;
        case WM_LBUTTONDOWN: {
            int hit = nav_hit(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (hit >= 0 && hit != g_page) show_page(hit);
            return 0;
        }
        case WM_KEYDOWN:
            if (wp == VK_F1) { show_page(P_ABOUT); return 0; }
            break;
        case WM_COMMAND: {
            int id = LOWORD(wp), code = HIWORD(wp);
            if (code == CBN_SELCHANGE) {
                if (id >= ID_VAR && id < ID_VAR + NPAGE) g_var = sel(HWND(lp));
                else if (id == ID_ZPRE || id == ID_ALTPRE || id == ID_KPRE || id == ID_BHPRE) {
                    preset(id, sel(HWND(lp)));
                    SendMessageW(HWND(lp), CB_SETCURSEL, 0, 0);
                }
                compute(g_page);
                InvalidateRect(h, nullptr, FALSE);
            } else if (code == EN_CHANGE) {
                compute(g_page);
                InvalidateRect(h, nullptr, FALSE);
            } else if (code == BN_CLICKED) {
                if (id == ID_CSV) save_csv();
                if (id == ID_FILM) lrofilm::ask(h, film_pack());
                if (id == ID_TEST) { compute(P_ABOUT); run_selftest(); }
            }
            return 0;
        }
        case WM_CTLCOLORSTATIC:
            if (HWND(lp) == g_testbox) { SetBkColor(HDC(wp), RGB(255, 255, 255)); return LRESULT(GetStockObject(WHITE_BRUSH)); }
            break;
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

CLSID png_clsid() {
    UINT n = 0, sz = 0;
    GetImageEncodersSize(&n, &sz);
    std::vector<BYTE> buf(sz);
    auto* e = reinterpret_cast<ImageCodecInfo*>(buf.data());
    GetImageEncoders(n, sz, e);
    for (UINT i = 0; i < n; ++i) if (!std::wcscmp(e[i].MimeType, L"image/png")) return e[i].Clsid;
    return CLSID{};
}
void shot(const std::wstring& path) {
    RedrawWindow(g_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    RECT r;
    GetWindowRect(g_hwnd, &r);
    HDC wdc = GetDC(g_hwnd), mdc = CreateCompatibleDC(wdc);
    HBITMAP hb = CreateCompatibleBitmap(wdc, r.right - r.left, r.bottom - r.top);
    HGDIOBJ old = SelectObject(mdc, hb);
    PrintWindow(g_hwnd, mdc, 2 /* PW_RENDERFULLCONTENT */);
    SelectObject(mdc, old);
    Bitmap b(hb, nullptr);
    CLSID c = png_clsid();
    b.Save(path.c_str(), &c, nullptr);
    DeleteObject(hb);
    DeleteDC(mdc);
    ReleaseDC(g_hwnd, wdc);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    int argc;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring shotdir = (argc >= 3 && !std::wcscmp(argv[1], L"--shot")) ? argv[2] : L"";
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    GdiplusStartupInput gsi;
    ULONG_PTR gtok;
    GdiplusStartup(&gtok, &gsi, nullptr);
    HDC sdc = GetDC(nullptr);
    g_s = GetDeviceCaps(sdc, LOGPIXELSX) / 96.0;
    ReleaseDC(nullptr, sdc);
    g_cfont = CreateFontW(-px(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_mono = CreateFontW(-px(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    for (int v = 0; v < NVAR; ++v) g_sum[v] = summary(v);
    {   // late data only: age if the young Universe had behaved like radiation (n = 2) instead of matter
        Net n = net_for(0);
        n.n = 2.0;
        g_age_rad = age_gyr(n);
        g_age_rad_r = ens(0, [](Member m) { m.n = 2.0; return age_gyr(m); });
    }
    WNDCLASSEXW wc{sizeof wc};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(hi, MAKEINTRESOURCE(1));
    wc.hIconSm = LoadIcon(hi, MAKEINTRESOURCE(1));
    wc.lpszClassName = L"TimeExplorerWindow";
    RegisterClassExW(&wc);
    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int W_ = std::min(px(1280), int(wa.right - wa.left)), H_ = std::min(px(820), int(wa.bottom - wa.top));
    std::wstring title = std::wstring(L"Time Explorer  –  ") + W(TE_VERSION);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             wa.left + (wa.right - wa.left - W_) / 2, wa.top + (wa.bottom - wa.top - H_) / 2, W_, H_,
                             nullptr, nullptr, hi, nullptr);
    build_pages();
    show_page(P_AGE);
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);
    if (lrofilm::wanted()) {            // --film: the program ends with the film
        if (!GetStdHandle(STD_OUTPUT_HANDLE) && AttachConsole(ATTACH_PARENT_PROCESS)) freopen("CONOUT$", "w", stdout);
        int code = 0;
        lrofilm::command(lrofilm::arguments(), film_pack(), &code);
        fflush(stdout);
        GdiplusShutdown(gtok);
        return code;
    }
    if (!shotdir.empty()) {
        struct S { int page; int field; const wchar_t* val; const wchar_t* name; };
        std::vector<S> shots = {{P_AGE, -1, nullptr, L"1_age"}, {P_Z, -1, nullptr, L"2_redshift"},
                                {P_Z, 1, L"1089.9", L"2b_redshift_cmb"}, {P_EXP, -1, nullptr, L"3_expansion"}, {P_EXP, 1, L"2", L"3b_deceleration"},
                                {P_AGE, 0, L"0", L"1b_age_late"},
                                {P_CLOCK, -1, nullptr, L"4_clock"}, {P_KEPLER, -1, nullptr, L"5_kepler"},
                                {P_BH, -1, nullptr, L"6_blackhole"}, {P_ARROW, -1, nullptr, L"7_arrow"},
                                {P_ABOUT, -1, nullptr, L"8_about"}};
        for (auto& s : shots) {
            show_page(s.page);
            if (s.field >= 0) {
                HWND fh = pg[s.page].f[s.field].h;
                wchar_t cls[32];
                GetClassNameW(fh, cls, 32);
                if (!std::wcscmp(cls, L"ComboBox")) {
                    SendMessageW(fh, CB_SETCURSEL, _wtoi(s.val), 0);
                    SendMessageW(g_hwnd, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(fh), CBN_SELCHANGE), LPARAM(fh));
                } else SetWindowTextW(fh, s.val);
            }
            if (s.page == P_ABOUT) run_selftest();
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            shot(shotdir + L"\\" + s.name + L".png");
        }
        DestroyWindow(g_hwnd);
    }
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (IsDialogMessageW(g_hwnd, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    GdiplusShutdown(gtok);
    return 0;
}
