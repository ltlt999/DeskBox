#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "gdiplus_inc.h"

namespace d2d {

bool available();

std::wstring info();

void shutdown();

bool frame_begin(HDC dc, int w, int h);

bool frame_end();
bool in_frame();

void clear(const Gdiplus::Color& c);
void set_clip(const RECT& r);
void clear_clip();
void push_clip(const RECT& r);
void pop_clip();

void fill_round_rect(const RECT& r, float radius, const Gdiplus::Color& fill);
void stroke_round_rect(const RECT& r, float radius, const Gdiplus::Color& line, float width);
void fill_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                       const Gdiplus::Color& fill);
void stroke_round_rect_c(const RECT& r, float tl, float tr, float br, float bl,
                         const Gdiplus::Color& line, float width);
void fill_rect(const RECT& r, const Gdiplus::Color& fill);
void line(int x1, int y1, int x2, int y2, const Gdiplus::Color& c, float w);
void arc(float x, float y, float w, float h, float start, float sweep,
         const Gdiplus::Color& c, float width);

void draw_text(const std::wstring& s, float x, float y, HFONT font, const Gdiplus::Color& c,
               uint64_t font_gen);

void draw_icon(const std::wstring& cache_key, const BYTE* px, int w, int h, const RECT& dest,
               bool hq);

void draw_glyph_bitmap(Gdiplus::Bitmap* bm, float x, float y);

void forget_icons();

}
