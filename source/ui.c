// SPDX-License-Identifier: MIT
// Minimal framebuffer UI: shapes, shared-font text, and decoded PNG/JPEG icons.
#define STB_IMAGE_IMPLEMENTATION
#define STB_TRUETYPE_IMPLEMENTATION
#include "ui.h"
#include "orbit_gpu.h"

#include "stb_image.h"
#include "stb_truetype.h"
#include "orbit_art.inc"
#include "orbit_settings_art.inc"
static unsigned char *orbit_pixels[3];
static int orbit_w[3],orbit_h[3];

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define GLYPH_CACHE_SIZE 256

typedef struct {
    unsigned codepoint;
    int pixel_height;
    int width;
    int height;
    int xoff;
    int yoff;
    unsigned char* bitmap;
    bool valid;
} GlyphCacheEntry;

static GlyphCacheEntry g_glyphs[GLYPH_CACHE_SIZE];
static int g_glyph_count;
static int g_glyph_next;

static void glyph_cache_clear(void) {
    for (int i = 0; i < GLYPH_CACHE_SIZE; i++) {
        if (g_glyphs[i].bitmap)
            stbtt_FreeBitmap(g_glyphs[i].bitmap, NULL);
        g_glyphs[i].bitmap = NULL;
        g_glyphs[i].valid = false;
    }
    g_glyph_count = 0;
    g_glyph_next = 0;
}

static const GlyphCacheEntry* glyph_for(Ui* ui, unsigned codepoint, int pixel_height,
                                        float scale) {
    for (int i = 0; i < g_glyph_count; i++) {
        if (g_glyphs[i].valid && g_glyphs[i].codepoint == codepoint &&
            g_glyphs[i].pixel_height == pixel_height)
            return &g_glyphs[i];
    }
    GlyphCacheEntry* slot;
    if (g_glyph_count < GLYPH_CACHE_SIZE) {
        slot = &g_glyphs[g_glyph_count++];
    } else {
        slot = &g_glyphs[g_glyph_next];
        g_glyph_next = (g_glyph_next + 1) % GLYPH_CACHE_SIZE;
        if (slot->bitmap)
            stbtt_FreeBitmap(slot->bitmap, NULL);
    }
    memset(slot, 0, sizeof(*slot));
    slot->codepoint = codepoint;
    slot->pixel_height = pixel_height;
    slot->bitmap = stbtt_GetCodepointBitmap(ui->font, scale, scale, (int)codepoint,
                                            &slot->width, &slot->height,
                                            &slot->xoff, &slot->yoff);
    slot->valid = true;
    return slot;
}

static unsigned utf8_next(const char** cursor) {
    const unsigned char* text = (const unsigned char*)*cursor;
    if (!*text)
        return 0;
    unsigned codepoint;
    int length;
    if (text[0] < 0x80) {
        codepoint = text[0];
        length = 1;
    } else if ((text[0] & 0xe0) == 0xc0) {
        codepoint = text[0] & 0x1f;
        length = 2;
    } else if ((text[0] & 0xf0) == 0xe0) {
        codepoint = text[0] & 0x0f;
        length = 3;
    } else if ((text[0] & 0xf8) == 0xf0) {
        codepoint = text[0] & 0x07;
        length = 4;
    } else {
        (*cursor)++;
        return '?';
    }
    for (int i = 1; i < length; i++) {
        if ((text[i] & 0xc0) != 0x80) {
            (*cursor)++;
            return '?';
        }
        codepoint = (codepoint << 6) | (text[i] & 0x3f);
    }
    *cursor += length;
    return codepoint;
}

static void put_pixel(Ui* ui, int x, int y, u32 color) {
    if (x < 0 || y < 0 || x >= UI_WIDTH || y >= UI_HEIGHT)
        return;
    if (ui->clip_active &&
        (x < ui->clip_x0 || y < ui->clip_y0 || x >= ui->clip_x1 || y >= ui->clip_y1))
        return;
    const u32 alpha = color >> 24;
    if (alpha == 0)
        return;
    u32* destination = &ui->pixels[(u32)y * (ui->stride / 4) + (u32)x];
    if (alpha == 0xff) {
        *destination = color;
        return;
    }
    const u32 old = *destination;
    const u32 old_r = old & 0xff;
    const u32 old_g = (old >> 8) & 0xff;
    const u32 old_b = (old >> 16) & 0xff;
    const u32 new_r = color & 0xff;
    const u32 new_g = (color >> 8) & 0xff;
    const u32 new_b = (color >> 16) & 0xff;
    const u32 inverse = 255 - alpha;
    *destination = RGBA8((new_r * alpha + old_r * inverse) / 255,
                         (new_g * alpha + old_g * inverse) / 255,
                         (new_b * alpha + old_b * inverse) / 255,
                         0xff);
}

/* -------------------------------------------------------------------------
 * V3 rendering helpers.
 *
 * V2 filled every shape pixel by pixel through put_pixel(), which is fine for
 * a handful of cards but too slow once a screen has gradients, shadows and
 * rounded corners. Everything below fills horizontal runs instead: one bounds
 * check per row, then a tight loop over the span.
 * ---------------------------------------------------------------------- */

static double monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0.0;
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

static int clamp_int(int value, int low, int high) {
    if (value < low)
        return low;
    if (value > high)
        return high;
    return value;
}

static u32 color_lerp(u32 from, u32 to, float t) {
    if (t <= 0.0f)
        return from;
    if (t >= 1.0f)
        return to;
    const int fr = (int)(from & 0xff);
    const int fg = (int)((from >> 8) & 0xff);
    const int fb = (int)((from >> 16) & 0xff);
    const int fa = (int)((from >> 24) & 0xff);
    const int tr = (int)(to & 0xff);
    const int tg = (int)((to >> 8) & 0xff);
    const int tb = (int)((to >> 16) & 0xff);
    const int ta = (int)((to >> 24) & 0xff);
    return RGBA8(fr + (int)((float)(tr - fr) * t),
                 fg + (int)((float)(tg - fg) * t),
                 fb + (int)((float)(tb - fb) * t),
                 fa + (int)((float)(ta - fa) * t));
}

/// Fills [x0, x1) on one row, honouring the clip rectangle and alpha.
static void fill_span(Ui* ui, int x0, int x1, int y, u32 color) {
    if (!ui->active || y < 0 || y >= UI_HEIGHT)
        return;
    int start = x0 < 0 ? 0 : x0;
    int end = x1 > UI_WIDTH ? UI_WIDTH : x1;
    if (ui->clip_active) {
        if (y < ui->clip_y0 || y >= ui->clip_y1)
            return;
        if (start < ui->clip_x0)
            start = ui->clip_x0;
        if (end > ui->clip_x1)
            end = ui->clip_x1;
    }
    if (end <= start)
        return;
    const u32 alpha = color >> 24;
    if (!alpha)
        return;
    u32* row = ui->pixels + (u32)y * (ui->stride / 4);
    if (alpha == 0xff) {
        for (int x = start; x < end; x++)
            row[x] = color;
        return;
    }
    const u32 inverse = 255 - alpha;
    const u32 sr = color & 0xff;
    const u32 sg = (color >> 8) & 0xff;
    const u32 sb = (color >> 16) & 0xff;
    for (int x = start; x < end; x++) {
        const u32 old = row[x];
        row[x] = RGBA8((sr * alpha + (old & 0xff) * inverse) / 255,
                       (sg * alpha + ((old >> 8) & 0xff) * inverse) / 255,
                       (sb * alpha + ((old >> 16) & 0xff) * inverse) / 255, 0xff);
    }
}

/// Blends `color` at `coverage` (0..1) into one pixel.
static void blend_cov(Ui* ui, int x, int y, u32 color, float coverage) {
    if (coverage <= 0.0f)
        return;
    if (coverage > 1.0f)
        coverage = 1.0f;
    const unsigned alpha = (unsigned)((float)(color >> 24) * coverage + 0.5f);
    if (!alpha)
        return;
    put_pixel(ui, x, y, (color & 0x00ffffffu) | (alpha << 24));
}

/// Fills a float span with a one-pixel anti-aliased edge on both sides.
static void fill_span_f(Ui* ui, float left, float right, int y, u32 color) {
    if (right <= left)
        return;
    const int left_pixel = (int)floorf(left);
    const int right_pixel = (int)ceilf(right);
    if (right_pixel - left_pixel <= 1) {
        blend_cov(ui, left_pixel, y, color, right - left);
        return;
    }
    blend_cov(ui, left_pixel, y, color, (float)left_pixel + 1.0f - left);
    blend_cov(ui, right_pixel - 1, y, color, right - (float)(right_pixel - 1));
    fill_span(ui, left_pixel + 1, right_pixel - 1, y, color);
}

/// Horizontal inset of a rounded rectangle at `row`, sub-pixel accurate.
static float rounded_inset(int row, int height, int radius) {
    if (radius <= 0)
        return 0.0f;
    const int top = row;
    const int bottom = height - 1 - row;
    float dy;
    if (top < radius)
        dy = (float)(radius - top) - 0.5f;
    else if (bottom < radius)
        dy = (float)(radius - bottom) - 0.5f;
    else
        return 0.0f;
    if (dy < 0.0f)
        dy = 0.0f;
    const float r = (float)radius;
    if (dy >= r)
        return r;
    /* Integrate two vertical sample points across each corner row. */
    const float a=fmaxf(0.f,dy-.25f), b=fminf(r,dy+.25f);
    return r-.5f*(sqrtf(fmaxf(0.f,r*r-a*a))+sqrtf(fmaxf(0.f,r*r-b*b)));
}

static void fill_rounded(Ui* ui, int x, int y, int width, int height, int radius,
                         u32 top, u32 bottom) {
    if (width <= 0 || height <= 0)
        return;
    radius = clamp_int(radius, 0, (width < height ? width : height) / 2);
    const bool gradient = top != bottom;
    const float denominator = height > 1 ? (float)(height - 1) : 1.0f;
    for (int row = 0; row < height; row++) {
        const float inset = rounded_inset(row, height, radius);
        const u32 color = gradient
                              ? color_lerp(top, bottom, (float)row / denominator)
                              : top;
        fill_span_f(ui, (float)x + inset, (float)(x + width) - inset, y + row,
                    color);
    }
}

void ui_rect_rounded(Ui* ui, int x, int y, int width, int height, int radius,
                     u32 color) {
    fill_rounded(ui, x, y, width, height, radius, color, color);
}

void ui_rect_rounded_outline(Ui* ui, int x, int y, int width, int height,
                             int radius, int thickness, u32 color) {
    if (width <= 0 || height <= 0 || thickness <= 0)
        return;
    radius = clamp_int(radius, 0, (width < height ? width : height) / 2);
    if (thickness * 2 >= width || thickness * 2 >= height) {
        fill_rounded(ui, x, y, width, height, radius, color, color);
        return;
    }
    const int inner_width = width - thickness * 2;
    const int inner_height = height - thickness * 2;
    const int inner_radius = radius > thickness ? radius - thickness : 0;
    for (int row = 0; row < height; row++) {
        const float outer = rounded_inset(row, height, radius);
        const int inner_row = row - thickness;
        if (inner_row >= 0 && inner_row < inner_height) {
            const float inner = rounded_inset(inner_row, inner_height, inner_radius) +
                                (float)thickness;
            fill_span_f(ui, (float)x + outer, (float)x + inner, y + row, color);
            fill_span_f(ui, (float)(x + width) - inner,
                        (float)(x + width) - outer, y + row, color);
        } else {
            fill_span_f(ui, (float)x + outer, (float)(x + width) - outer, y + row,
                        color);
        }
    }
}

void ui_fill_gradient(Ui* ui, int x, int y, int width, int height, int radius,
                      u32 top, u32 bottom) {
    fill_rounded(ui, x, y, width, height, radius, top, bottom);
}

typedef struct {
    int width, height, radius, spread;
    int mask_w, mask_h;
    unsigned char* mask;
    bool built;
} ShadowMask;

static ShadowMask g_shadow_mask;

/* The mask depends only on the card geometry, so it is built once and reused
 * for every card of the same size instead of running sqrtf per pixel per frame. */
static void shadow_mask_prepare(ShadowMask* c, int width, int height, int radius,
                                int spread) {
    if (c->built && c->width == width && c->height == height &&
        c->radius == radius && c->spread == spread)
        return;
    free(c->mask);
    memset(c, 0, sizeof(*c));
    c->width = width;
    c->height = height;
    c->radius = radius;
    c->spread = spread;
    c->mask_w = width + spread * 2;
    c->mask_h = height + spread * 2;
    c->built = true;
    const size_t bytes = (size_t)c->mask_w * (size_t)c->mask_h;
    c->mask = malloc(bytes);
    if (!c->mask) {
        c->mask_w = c->mask_h = 0;
        return;
    }
    const float r = (float)radius;
    const float half_w = (float)width * 0.5f;
    const float half_h = (float)height * 0.5f;
    const float spread_f = (float)spread;
    for (int my = 0; my < c->mask_h; my++) {
        const float dy = fabsf((float)my + 0.5f - half_h) - (half_h - r);
        for (int mx = 0; mx < c->mask_w; mx++) {
            const float dx = fabsf((float)mx + 0.5f - half_w) - (half_w - r);
            const float outside_x = dx > 0.0f ? dx : 0.0f;
            const float outside_y = dy > 0.0f ? dy : 0.0f;
            const float inside_x = dx < 0.0f ? dx : 0.0f;
            const float inside_y = dy < 0.0f ? dy : 0.0f;
            const float inside = inside_x > inside_y ? inside_x : inside_y;
            const float distance =
                outside_x * outside_x + outside_y * outside_y > 0.0f
                    ? sqrtf(outside_x * outside_x + outside_y * outside_y) + inside - r
                    : inside - r;
            unsigned char value = 0;
            if (distance > 0.0f && distance < spread_f) {
                float falloff = 1.0f - distance / spread_f;
                falloff *= falloff;
                const int a = clamp_int((int)(falloff * 255.0f + 0.5f), 0, 255);
                value = (unsigned char)a;
            }
            c->mask[(size_t)my * (size_t)c->mask_w + (size_t)mx] = value;
        }
    }
}

void ui_shadow(Ui* ui, int x, int y, int width, int height, int radius,
               int spread, int alpha) {
    if (width <= 0 || height <= 0 || spread <= 0 || alpha <= 0)
        return;
    radius = clamp_int(radius, 0, (width < height ? width : height) / 2);
    shadow_mask_prepare(&g_shadow_mask, width, height, radius, spread);
    if (!g_shadow_mask.mask || g_shadow_mask.mask_w <= 0)
        return;
    for (int my = 0; my < g_shadow_mask.mask_h; my++) {
        const int py = y - spread + my;
        if (py < 0 || py >= UI_HEIGHT)
            continue;
        const unsigned char* row =
            g_shadow_mask.mask + (size_t)my * (size_t)g_shadow_mask.mask_w;
        for (int mx = 0; mx < g_shadow_mask.mask_w; mx++) {
            if (!row[mx])
                continue;
            const int px = x - spread + mx;
            if (px < 0 || px >= UI_WIDTH)
                continue;
            const int a = (int)row[mx] * alpha / 255;
            if (a > 0)
                put_pixel(ui, px, py, RGBA8(0, 0, 0, (u32)a));
        }
    }
}
void ui_line(Ui* ui, int x0, int y0, int x1, int y1, int thickness, u32 color) {
    if (thickness <= 0)
        return;
    const float dx = (float)(x1 - x0);
    const float dy = (float)(y1 - y0);
    const float length_sq = dx * dx + dy * dy;
    const float half = (float)thickness * 0.5f;
    const int pad = thickness + 1;
    const int min_x = clamp_int((x0 < x1 ? x0 : x1) - pad, 0, UI_WIDTH - 1);
    const int max_x = clamp_int((x0 > x1 ? x0 : x1) + pad, 0, UI_WIDTH - 1);
    const int min_y = clamp_int((y0 < y1 ? y0 : y1) - pad, 0, UI_HEIGHT - 1);
    const int max_y = clamp_int((y0 > y1 ? y0 : y1) + pad, 0, UI_HEIGHT - 1);
    for (int py = min_y; py <= max_y; py++) {
        for (int px = min_x; px <= max_x; px++) {
            float t = 0.0f;
            if (length_sq > 0.0f) {
                t = (((float)px + 0.5f - (float)x0) * dx +
                     ((float)py + 0.5f - (float)y0) * dy) / length_sq;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
            }
            const float qx = (float)x0 + t * dx;
            const float qy = (float)y0 + t * dy;
            const float ddx = (float)px + 0.5f - qx;
            const float ddy = (float)py + 0.5f - qy;
            const float distance = sqrtf(ddx * ddx + ddy * ddy) - half;
            blend_cov(ui, px, py, color, 0.5f - distance);
        }
    }
}

void ui_circle(Ui* ui, int center_x, int center_y, int radius, u32 color) {
    if (radius <= 0)
        return;
    const float r = (float)radius;
    for (int row = -radius; row <= radius; row++) {
        const float dy = (float)row + 0.5f;
        const float remaining = r * r - dy * dy;
        if (remaining <= 0.0f)
            continue;
        const float half = sqrtf(remaining);
        fill_span_f(ui, (float)center_x - half, (float)center_x + half,
                    center_y + row, color);
    }
}

int ui_init(Ui* ui, char* err, size_t err_size) {
    glyph_cache_clear();
    memset(ui, 0, sizeof(*ui));
    Result rc = plInitialize(PlServiceType_User);
    if (R_FAILED(rc)) {
        if (err && err_size)
            snprintf(err, err_size, "plInitialize failed 0x%x", rc);
        return -1;
    }
    ui->pl_open = true;
    rc = plGetSharedFontByType(&ui->font_data, PlSharedFontType_Standard);
    if (R_FAILED(rc)) {
        if (err && err_size)
            snprintf(err, err_size, "shared font failed 0x%x", rc);
        ui_exit(ui);
        return -1;
    }
    ui->font = calloc(1, sizeof(stbtt_fontinfo));
    if (!ui->font || !stbtt_InitFont(ui->font, ui->font_data.address, 0)) {
        if (err && err_size)
            snprintf(err, err_size, "cannot parse shared font");
        ui_exit(ui);
        return -1;
    }
#ifdef ORBIT_GPU
    ui->gpu_pixels=malloc(UI_WIDTH*UI_HEIGHT*sizeof(u32));
    if(ui->gpu_pixels&&orbit_gpu_init()){ui->gpu=true;return 0;}
    free(ui->gpu_pixels);ui->gpu_pixels=NULL;
#endif
    rc = framebufferCreate(&ui->framebuffer, nwindowGetDefault(), UI_WIDTH, UI_HEIGHT,
                           PIXEL_FORMAT_RGBA_8888, 2);
    if (R_FAILED(rc)) {
        if (err && err_size)
            snprintf(err, err_size, "framebufferCreate failed 0x%x", rc);
        ui_exit(ui);
        return -1;
    }
    framebufferMakeLinear(&ui->framebuffer);
    ui->framebuffer_open = true;
    return 0;
}

/* Cache only the arriving view. A new draw supersedes an unfinished animation.
 * Frame pacing is a ceiling, independent of the display's presentation interval. */
static bool gpu_animation,gpu_busy,gpu_ready,gpu_layout_pending,gpu_was_busy;
static int gpu_tab;
void ui_orbit_tab(int tab){gpu_tab=tab;}
void ui_orbit_layout_changed(void){gpu_layout_pending=true;}
static double gpu_last,gpu_start;
static bool visual_qa;
static double qa_last,present_last,present_interval;
static unsigned boot_ms;
static uint32_t *qa_pixels;
static void (*visual_hook)(const uint32_t*,unsigned,unsigned,unsigned,unsigned);
void ui_visual_qa(bool enabled){visual_qa=enabled;if(!enabled){free(qa_pixels);qa_pixels=NULL;}}
void ui_visual_hook(void (*hook)(const uint32_t*,unsigned,unsigned,unsigned,unsigned)){visual_hook=hook;}
void ui_boot_ms(unsigned ms){boot_ms=ms;}
static void ui_visual_presented(Ui*ui){
    double now=monotonic_ms();
    if(present_last>0&&now-present_last<250)present_interval=present_interval>0?present_interval*.80+(now-present_last)*.20:now-present_last;
    else present_interval=0;
    present_last=now;
    if(!visual_qa||gpu_busy||!visual_hook||now-qa_last<125.)return;
    qa_last=now;
    if(!qa_pixels)qa_pixels=malloc(640*360*4);
    if(!qa_pixels)return;
    bool ok=false;
    if(ui->gpu)ok=orbit_gpu_capture(qa_pixels);
    else if(ui->pixels){for(int y=0;y<360;y++)for(int x=0;x<640;x++)qa_pixels[y*640+x]=ui->pixels[(y*2)*(ui->stride/4)+x*2];ok=true;}
    if(ok)visual_hook(qa_pixels,640,present_interval>0?(unsigned)(10000./present_interval):0,(unsigned)(present_interval*1000),boot_ms);
}
void ui_orbit_busy(bool busy){gpu_busy=busy;}
void ui_orbit_focus(Ui*ui,int x,int y,int w,int h,int radius){
    if(!ui||!ui->gpu||!gpu_animation||w<12||h<12)return;
    if(ui->clip_active&&(x<ui->clip_x0||y<ui->clip_y0||x+w>ui->clip_x1||y+h>ui->clip_y1))return;
    if(radius>w/2)radius=w/2;if(radius>h/2)radius=h/2;
    orbit_gpu_focus(x,y,w,h,radius);
}
static struct { int page,next; bool capture,playing; double start,last; u32*image; } motion={.page=-1,.next=-1};
void ui_orbit_launch(int x,int y,int w,int h){orbit_gpu_launch(x,y,w,h);}
/* Native launch artwork: a restrained orbital accent even on the CPU path.
 * It never delays the actual launch or introduces another progress screen. */
void ui_orbit_launch_effect(Ui*ui,int x,int y,int w,int h,bool portal){
    if(!gpu_animation||gpu_busy||!ui->active)return;
    const int cx=x+w/2,cy=y+h/2;
    const float rx=w*.72f,ry=h*(portal?.29f:.38f);
    const float tilt=portal?-.19f:-.36f,cs=cosf(tilt),sn=sinf(tilt);
    for(int ring=0;ring<2;ring++){
        int px=0,py=0;
        for(int i=0;i<=64;i++){
            float a=i*6.2831853f/64.f;
            float xx=cosf(a)*(rx+ring*7), yy=sinf(a)*(ry+ring*5);
            int nx=cx+(int)(xx*cs-yy*sn),ny=cy+(int)(xx*sn+yy*cs);
            if(i&&((nx<x||nx>=x+w||ny<y||ny>=y+h)&&(px<x||px>=x+w||py<y||py>=y+h))){
                u32 color=portal?(ring?0x807d73d0u:0xbbffb05au):(ring?0x607ddc8bu:0xbbffdc65u);
                ui_line(ui,px,py,nx,ny,ring?1:2,color);
            }
            px=nx;py=ny;
        }
    }
}
void ui_orbit_enter(int page,bool enabled){
    gpu_animation=enabled;
    motion.next=page;
}
/* CPU fallback: reuse the last raster and touch only narrow background
 * ribbons. No decoding, new drawing tree, network or filesystem work. */
static void orbit_cpu_ribbons(Ui*ui,double now){
    float y1[UI_WIDTH],y2[UI_WIDTH];
    float phase=(float)fmod(now/1000.,3600.)*.23f;
    for(int x=90;x<UI_WIDTH;x++){
        float f=x/(float)UI_WIDTH;
        y1[x]=137.f+54.f*sinf(f*7.1f-phase)+25.f*sinf(f*14.f+phase);
        y2[x]=504.f+64.f*sinf(f*5.4f+phase*.68f);
    }
    const int purple=gpu_tab==6||gpu_tab==4;
    for(int x=90;x<UI_WIDTH;x+=1){
        for(int band=0;band<2;band++){
            int cy=(int)(band?y2[x]:y1[x]);
            for(int y=cy-22;y<=cy+22;y++){
                if(y<90||y>=640)continue;
                u32 *dst=ui->pixels+y*(ui->stride/4)+x;
                u32 c=*dst;unsigned r=c&255,g=(c>>8)&255,b=(c>>16)&255;
                unsigned peak=r>g?r:g;peak=peak>b?peak:b;
                if(peak>=63)continue;
                unsigned light=(unsigned)((22-abs(y-cy))*(63-peak)/63);
                r+=purple?light/3:light/7;g+=purple?light/3:light/2;b+=light;
                *dst=0xff000000u|(b<<16)|(g<<8)|r;
            }
        }
    }
}
static void orbit_blit(Ui*ui,double progress,double now){
    double t=1.-progress;
    int offset=0;
    int alpha=(int)(256-30*t*t*t);
    for(int y=0;y<UI_HEIGHT;y++){
        u32*dst=ui->pixels+y*(ui->stride/4);
        const u32*src=motion.image+y*UI_WIDTH;
        if(y<108||y>=640||alpha==256){memcpy(dst,src,UI_WIDTH*sizeof(u32));continue;}
        memcpy(dst,src,90*sizeof(u32));
        for(int x=90;x<UI_WIDTH;x++){
            u32 c=src[x<90+offset?90:x-offset];
            dst[x]=0xff000000u|((((c&0xff00ffu)*alpha)>>8)&0xff00ffu)|((((c&0xff00u)*alpha)>>8)&0xff00u);
        }
    }
    orbit_cpu_ribbons(ui,now);
}
static void gpu_fallback(Ui*ui){
    orbit_gpu_close();ui->gpu=false;gpu_ready=false;motion.playing=false;
    Result rc=framebufferCreate(&ui->framebuffer,nwindowGetDefault(),UI_WIDTH,UI_HEIGHT,PIXEL_FORMAT_RGBA_8888,2);
    if(R_SUCCEEDED(rc)){
        framebufferMakeLinear(&ui->framebuffer);ui->framebuffer_open=true;
        u32*dst=framebufferBegin(&ui->framebuffer,&ui->stride);
        if(dst){for(int y=0;y<UI_HEIGHT;y++)memcpy(dst+y*(ui->stride/4),ui->gpu_pixels+y*UI_WIDTH,UI_WIDTH*4);framebufferEnd(&ui->framebuffer);}
    }
    free(ui->gpu_pixels);ui->gpu_pixels=NULL;ui->pixels=NULL;
}
void ui_orbit_tick(Ui*ui){
    if(ui->gpu){
        if(!gpu_ready||ui->active||!gpu_animation)return;
        if(gpu_busy){gpu_was_busy=true;return;}
        double now=monotonic_ms();
        if(gpu_was_busy){gpu_was_busy=false;motion.playing=false;gpu_last=now;}
        if(now-gpu_last<(motion.playing?1000./60.:1000./30.))return;
        double t=motion.playing?(now-gpu_start)/150.:1.;
        if(t>=1.){t=1.;motion.playing=false;}
        float ease=1.f-(float)pow(1.-t,3.);
        if(!orbit_gpu_present(NULL,ease,(float)fmod(now/1000.,3600.),true))gpu_fallback(ui);else ui_visual_presented(ui);
        gpu_last=now;return;
    }
    if(!motion.image||ui->active||!gpu_animation||!gpu_ready||!ui->framebuffer_open)return;
    if(gpu_busy){gpu_was_busy=true;return;}
    double now=monotonic_ms();
    if(gpu_was_busy){gpu_was_busy=false;motion.playing=false;motion.last=now;}
    if(now-motion.last<(motion.playing?1000./60.:1000./15.))return;
    ui->pixels=framebufferBegin(&ui->framebuffer,&ui->stride);
    if(!ui->pixels){motion.playing=false;return;}
    motion.last=monotonic_ms();
    double t=motion.playing?(motion.last-motion.start)/150.:1.;
    if(t>=1.){t=1.;motion.playing=false;}
    orbit_blit(ui,t,motion.last);
    ui_visual_presented(ui);framebufferEnd(&ui->framebuffer);ui->pixels=NULL;

}

void ui_exit(Ui* ui) {
    ui_visual_qa(false);
    if(ui->gpu)orbit_gpu_close();ui->gpu=false;free(ui->gpu_pixels);ui->gpu_pixels=NULL;gpu_ready=false;
    free(motion.image);motion.image=NULL;motion.playing=false;
    for(int i=0;i<3;i++){stbi_image_free(orbit_pixels[i]);orbit_pixels[i]=NULL;}
    if (ui->framebuffer_open) {
        framebufferClose(&ui->framebuffer);
        ui->framebuffer_open = false;
    }
    free(ui->font);
    ui->font = NULL;
    glyph_cache_clear();
    if (ui->pl_open) {
        plExit();
        ui->pl_open = false;
    }
}

void ui_clip_set(Ui* ui, int x, int y, int width, int height) {
    if (!ui)
        return;
    if (width <= 0 || height <= 0) {
        ui_clip_clear(ui);
        return;
    }
    int x0 = x;
    int y0 = y;
    int x1 = x + width;
    int y1 = y + height;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > UI_WIDTH) x1 = UI_WIDTH;
    if (y1 > UI_HEIGHT) y1 = UI_HEIGHT;
    ui->clip_x0 = x0;
    ui->clip_y0 = y0;
    ui->clip_x1 = x1 > x0 ? x1 : x0;
    ui->clip_y1 = y1 > y0 ? y1 : y0;
    ui->clip_active = true;
}

void ui_clip_clear(Ui* ui) {
    if (!ui)
        return;
    ui->clip_active = false;
    ui->clip_x0 = 0;
    ui->clip_y0 = 0;
    ui->clip_x1 = UI_WIDTH;
    ui->clip_y1 = UI_HEIGHT;
}

void ui_begin(Ui* ui) {
    motion.capture=false;motion.next=-1;gpu_animation=false;orbit_gpu_focus(0,0,0,0,0);orbit_gpu_launch(0,0,0,0);
    ui->frame_start_ms = monotonic_ms();
    if(ui->gpu){ui->pixels=ui->gpu_pixels;ui->stride=UI_WIDTH*4;}
    else ui->pixels=ui->framebuffer_open?framebufferBegin(&ui->framebuffer,&ui->stride):NULL;
    ui->active = ui->pixels != NULL;
    ui_clip_clear(ui);
}

static void (*frame_hook)(const Ui*);
void ui_set_frame_hook(void (*hook)(const Ui*)) { frame_hook=hook; }

static void ui_record_frame(Ui*ui){
 ui->last_frame_ms=(float)(monotonic_ms()-ui->frame_start_ms);
 ui->frame_samples[ui->frame_head++%120]=ui->last_frame_ms;
 ui->frame_count++;
}
bool ui_frame_stats(const Ui*ui,float*avg,float*p95,float*max){
 unsigned n=ui->frame_count<120?ui->frame_count:120;if(!n)return false;
 float a[120],sum=0;for(unsigned i=0;i<n;i++){a[i]=ui->frame_samples[i];sum+=a[i];}
 for(unsigned i=1;i<n;i++){float v=a[i];unsigned j=i;while(j&&a[j-1]>v){a[j]=a[j-1];j--;}a[j]=v;}
 *avg=sum/n;*p95=a[(n*95+99)/100-1];*max=a[n-1];return true;
}
void ui_end(Ui* ui) {
    if (ui->active) {
        if(frame_hook)frame_hook(ui);
        motion.capture=gpu_animation&&!gpu_busy&&motion.page>=0&&motion.next>=0&&(motion.page!=motion.next||gpu_layout_pending);
        gpu_layout_pending=false;
        if(motion.next>=0)motion.page=motion.next;
        if(ui->gpu){
            double now=monotonic_ms();gpu_ready=true;gpu_last=now;
            if(motion.capture){gpu_start=now;motion.playing=true;}
            else if(!gpu_animation||gpu_busy||now-gpu_start>=150.)motion.playing=false;
            orbit_gpu_scene(motion.page==200?2:motion.page==201?3:motion.page>=100?1:0);
            orbit_gpu_theme(gpu_tab);
            float progress=motion.playing?1.f-(float)pow(1.-fmin(1.,(now-gpu_start)/150.),3.):1.f;
            if(!orbit_gpu_present(ui->gpu_pixels,progress,(float)fmod(now/1000.,3600.),gpu_animation&&!gpu_busy))gpu_fallback(ui);else ui_visual_presented(ui);
            ui->active=false;ui_record_frame(ui);return;
        }
        /* Keep just one immutable fallback frame, reused for transitions and
         * ambient motion. Do not retain it if animations are disabled. */
        if(gpu_animation){
            if(!motion.image)motion.image=malloc(UI_WIDTH*UI_HEIGHT*sizeof(u32));
            if(motion.image){
                for(int y=0;y<UI_HEIGHT;y++)memcpy(motion.image+y*UI_WIDTH,ui->pixels+y*(ui->stride/4),UI_WIDTH*4);
                gpu_ready=true;
                double now=monotonic_ms();motion.last=now;
                if(motion.capture){motion.start=now;motion.playing=true;}
                else if(now-motion.start>=150.)motion.playing=false;
                double progress=motion.playing?fmin(1.,(now-motion.start)/150.):1.;
                if(!gpu_busy)orbit_blit(ui,progress,now);
            }
        }else{motion.playing=false;gpu_ready=false;if(!gpu_animation){free(motion.image);motion.image=NULL;}}
        ui_visual_presented(ui);framebufferEnd(&ui->framebuffer);
        ui->active = false;ui_record_frame(ui);
    }
}

void ui_clear(Ui* ui, u32 color) {
    if (!ui->active)
        return;
    const u32 pitch = ui->stride / 4;
    const unsigned char b0 = (unsigned char)(color & 0xff);
    const bool uniform = b0 == (unsigned char)((color >> 8) & 0xff) &&
                         b0 == (unsigned char)((color >> 16) & 0xff) &&
                         b0 == (unsigned char)((color >> 24) & 0xff);
    for (u32 y = 0; y < UI_HEIGHT; y++) {
        u32* row = ui->pixels + (size_t)y * pitch;
        if (uniform) {
            memset(row, b0, (size_t)UI_WIDTH * sizeof(u32));
            continue;
        }
        for (u32 x = 0; x + 1 < UI_WIDTH; x += 2) {
            row[x] = color;
            row[x + 1] = color;
        }
    }
}

void ui_rect(Ui* ui, int x, int y, int width, int height, u32 color) {
    if (width <= 0 || height <= 0)
        return;
    for (int row = y; row < y + height; row++)
        fill_span(ui, x, x + width, row, color);
}

static float font_scale(const Ui* ui, int pixel_height) {
    return stbtt_ScaleForPixelHeight(ui->font, (float)pixel_height);
}

int ui_text_width(Ui* ui, const char* text, int pixel_height) {
    if (!text || !*text)
        return 0;
    const float scale = font_scale(ui, pixel_height);
    const char* cursor = text;
    float width = 0;
    unsigned previous = 0;
    for (;;) {
        const unsigned codepoint = utf8_next(&cursor);
        if (!codepoint)
            break;
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(ui->font, (int)codepoint, &advance, &bearing);
        width += advance * scale;
        if (previous)
            width += stbtt_GetCodepointKernAdvance(ui->font, (int)previous, (int)codepoint) * scale;
        previous = codepoint;
    }
    return (int)(width + 0.5f);
}

void ui_text(Ui* ui, int x, int y, const char* text, int pixel_height, u32 color) {
    if (!text || !*text)
        return;
    const float scale = font_scale(ui, pixel_height);
    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
    stbtt_GetFontVMetrics(ui->font, &ascent, &descent, &line_gap);
    const int baseline = y + (int)(ascent * scale + 0.5f);
    const char* cursor = text;
    float pen = (float)x;
    unsigned previous = 0;
    for (;;) {
        const unsigned codepoint = utf8_next(&cursor);
        if (!codepoint)
            break;
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(ui->font, (int)codepoint, &advance, &bearing);
        if (previous)
            pen += stbtt_GetCodepointKernAdvance(ui->font, (int)previous, (int)codepoint) * scale;
        const GlyphCacheEntry* glyph = glyph_for(ui, codepoint, pixel_height, scale);
        if (glyph && glyph->bitmap) {
            const int draw_x = (int)(pen + 0.5f) + glyph->xoff;
            const int draw_y = baseline + glyph->yoff;
            for (int row = 0; row < glyph->height; row++) {
                for (int column = 0; column < glyph->width; column++) {
                    const u32 coverage = glyph->bitmap[row * glyph->width + column];
                    if (!coverage)
                        continue;
                    const u32 alpha = (coverage * (color >> 24)) / 255;
                    put_pixel(ui, draw_x + column, draw_y + row,
                              (color & 0x00ffffff) | (alpha << 24));
                }
            }
        }
        pen += advance * scale;
        previous = codepoint;
    }
}

void ui_text_truncated(Ui* ui, int x, int y, const char* text, int pixel_height,
                       u32 color, int max_width) {
    if (!text)
        return;
    const float scale = font_scale(ui, pixel_height);
    const char* cursor = text;
    char output[256];
    size_t used = 0;
    float width = 0;
    unsigned previous = 0;
    bool truncated=false;
    for (;;) {
        const char* start = cursor;
        const unsigned codepoint = utf8_next(&cursor);
        if (!codepoint)
            break;
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(ui->font, (int)codepoint, &advance, &bearing);
        float add = advance * scale;
        if (previous)
            add += stbtt_GetCodepointKernAdvance(ui->font, (int)previous, (int)codepoint) * scale;
        if (width + add > (float)max_width){truncated=true;break;}
        const size_t bytes = (size_t)(cursor - start);
        if (used + bytes >= sizeof(output)){truncated=true;break;}
        memcpy(output + used, start, bytes);
        used += bytes;
        width += add;
        previous = codepoint;
    }
    output[used] = '\0';
    if(truncated){
        while(used && (used+3>=sizeof output || ui_text_width(ui,output,pixel_height)+ui_text_width(ui,"...",pixel_height)>max_width)){
            do{used--;}while(used&&((unsigned char)output[used]&0xc0)==0x80);
            output[used]=0;
        }
        if(ui_text_width(ui,"...",pixel_height)<=max_width){memcpy(output+used,"...",4);}
    }
    ui_text(ui, x, y, output, pixel_height, color);
}

void ui_text_wrap(Ui* ui, int x, int y, const char* text, int pixel_height,
                  u32 color, int max_width, int max_lines, int line_height) {
    if (!text)
        return;
    const float scale = font_scale(ui, pixel_height);
    char line[256];
    size_t used = 0;
    float width = 0;
    unsigned previous = 0;
    int lines = 0;
    const char* cursor = text;
    while (*cursor && lines < max_lines) {
        const char* start = cursor;
        const unsigned codepoint = utf8_next(&cursor);
        if (codepoint == '\n') {
            line[used] = '\0';
            ui_text(ui, x, y + lines * line_height, line, pixel_height, color);
            used = 0;
            width = 0;
            previous = 0;
            lines++;
            continue;
        }
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(ui->font, (int)codepoint, &advance, &bearing);
        float add = advance * scale;
        if (previous)
            add += stbtt_GetCodepointKernAdvance(ui->font, (int)previous, (int)codepoint) * scale;
        if (width + add > (float)max_width && used) {
            line[used] = '\0';
            ui_text(ui, x, y + lines * line_height, line, pixel_height, color);
            lines++;
            used = 0;
            width = 0;
            previous = 0;
            if (lines >= max_lines)
                break;
        }
        const size_t bytes = (size_t)(cursor - start);
        if (used + bytes >= sizeof(line))
            break;
        memcpy(line + used, start, bytes);
        used += bytes;
        width += add;
        previous = codepoint;
    }
    if (used && lines < max_lines) {
        line[used] = '\0';
        ui_text(ui, x, y + lines * line_height, line, pixel_height, color);
    }
}

void ui_markdown_wrap(Ui* ui, int x, int y, const char* text, int pixel_height,
                      u32 color, int max_width, int max_lines, int line_height) {
    if (!text)
        return;
    char plain[1024];
    size_t used = 0;
    int line_start = 1;
    for (const char* p = text; *p && used + 1 < sizeof(plain); p++) {
        if (*p == '\n') {
            plain[used++] = '\n';
            line_start = 1;
            continue;
        }
        if (line_start) {
            while (*p == ' ' || *p == '\t' || *p == '#' || *p == '>')
                p++;
            if (*p == '-' || *p == '*') {
                while (*p == '-' || *p == '*')
                    p++;
                if (*p == ' ') {
                    plain[used++] = '\xE2';
                    if (used + 2 < sizeof(plain)) {
                        plain[used++] = '\x80';
                        plain[used++] = '\xA2';
                    }
                }
            }
            line_start = 0;
        }
        if ((p[0] == '*' && p[1] == '*') || (p[0] == '_' && p[1] == '_')) {
            p++;
            continue;
        }
        if (*p == '`')
            continue;
        if (p[0] == '!' && p[1] == '[') {
            while (*p && *p != ')' && *p != '\n')
                p++;
            continue;
        }
        if (*p == '[') {
            const char* close = strchr(p, ']');
            if (close && close[1] == '(') {
                for (const char* label = p + 1; label < close && used + 1 < sizeof(plain); label++)
                    plain[used++] = *label;
                p = close;
                while (*p && *p != ')' && *p != '\n')
                    p++;
                continue;
            }
        }
        if (*p == '<') {
            const char* close = strchr(p, '>');
            if (close) {
                if (strncmp(p + 1, "http://", 7) == 0 || strncmp(p + 1, "https://", 8) == 0) {
                    for (const char* label = p + 1; label < close && used + 1 < sizeof(plain); label++)
                        plain[used++] = *label;
                }
                p = close;
                continue;
            }
        }
        plain[used++] = *p;
    }
    plain[used] = '\0';
    ui_text_wrap(ui, x, y, plain, pixel_height, color, max_width, max_lines, line_height);
}

void ui_image(Ui* ui, int x, int y, int width, int height,
              const u32* pixels, int image_width, int image_height) {
    if (!pixels || image_width <= 0 || image_height <= 0 || width <= 0 || height <= 0)
        return;
    if (width == image_width && height == image_height) {
        for (int row = 0; row < height; row++)
            for (int column = 0; column < width; column++)
                put_pixel(ui, x + column, y + row,
                          pixels[row * image_width + column]);
        return;
    }
    const float scale_x = (float)width / (float)image_width;
    const float scale_y = (float)height / (float)image_height;
    const float scale = scale_x < scale_y ? scale_x : scale_y;
    const int draw_width = (int)(image_width * scale);
    const int draw_height = (int)(image_height * scale);
    const int offset_x = x + (width - draw_width) / 2;
    const int offset_y = y + (height - draw_height) / 2;
    for (int row = 0; row < draw_height; row++) {
        const int source_y = row * image_height / draw_height;
        for (int column = 0; column < draw_width; column++) {
            const int source_x = column * image_width / draw_width;
            put_pixel(ui, offset_x + column, offset_y + row,
                      pixels[source_y * image_width + source_x]);
        }
    }
}

void ui_image_rounded(Ui* ui, int x, int y, int width, int height, int radius,
                      const u32* pixels, int image_width, int image_height) {
    if (!pixels || image_width <= 0 || image_height <= 0 || width <= 0 ||
        height <= 0)
        return;
    radius = clamp_int(radius, 0, (width < height ? width : height) / 2);
    if (radius == 0) {
        ui_image(ui, x, y, width, height, pixels, image_width, image_height);
        return;
    }
    const float scale_x = (float)width / (float)image_width;
    const float scale_y = (float)height / (float)image_height;
    const float scale = scale_x < scale_y ? scale_x : scale_y;
    const int draw_width = (int)(image_width * scale);
    const int draw_height = (int)(image_height * scale);
    const int offset_x = x + (width - draw_width) / 2;
    const int offset_y = y + (height - draw_height) / 2;
    for (int row = 0; row < draw_height; row++) {
        const int source_y = row * image_height / draw_height;
        const int target_y = offset_y + row;
        const float inset = rounded_inset(target_y - y, height, radius);
        const float left = (float)x + inset;
        const float right = (float)(x + width) - inset;
        for (int column = 0; column < draw_width; column++) {
            const int source_x = column * image_width / draw_width;
            const int target_x = offset_x + column;
            const float center = (float)target_x + 0.5f;
            float coverage = 1.0f;
            if (center < left)
                continue;
            if (center > right)
                continue;
            if (center < left + 1.0f)
                coverage = center - left;
            else if (center > right - 1.0f)
                coverage = right - center;
            blend_cov(ui, target_x, target_y,
                      pixels[source_y * image_width + source_x], coverage);
        }
    }
}

/* --- Perspective-correct textured quad rasterizer (3D game boxes) ------ */
typedef struct {
    float x, y;
    float u, v, w; /* u/depth, v/depth, 1/depth */
} QuadVert;

static QuadVert quad_vert(const float corner[2], float depth, float u, float v) {
    QuadVert q;
    q.x = corner[0];
    q.y = corner[1];
    q.w = depth > 0.05f ? 1.0f / depth : 20.0f;
    q.u = u * q.w;
    q.v = v * q.w;
    return q;
}

static bool quad_edge(QuadVert a, QuadVert b, float y, QuadVert* out) {
    if ((y < a.y && y < b.y) || (y >= a.y && y >= b.y))
        return false;
    float t = (y - a.y) / (b.y - a.y);
    out->x = a.x + (b.x - a.x) * t;
    out->y = y;
    out->u = a.u + (b.u - a.u) * t;
    out->v = a.v + (b.v - a.v) * t;
    out->w = a.w + (b.w - a.w) * t;
    return true;
}

static void ui_quad_tri(Ui* ui, QuadVert a, QuadVert b, QuadVert c,
                        const u32* pixels, int iw, int ih, float shade) {
    if (b.y < a.y) { QuadVert t = a; a = b; b = t; }
    if (c.y < b.y) { QuadVert t = b; b = c; c = t; }
    if (b.y < a.y) { QuadVert t = a; a = b; b = t; }
    if (c.y <= a.y) return;
    int y_start = (int)ceilf(a.y - 0.5f);
    int y_end = (int)floorf(c.y - 0.5f);
    if (y_start < 0) y_start = 0;
    if (y_end >= UI_HEIGHT) y_end = UI_HEIGHT - 1;
    for (int y = y_start; y <= y_end; y++) {
        float sy = (float)y + 0.5f;
        QuadVert hits[2];
        int count = 0;
        QuadVert h;
        if (quad_edge(a, b, sy, &h)) hits[count++] = h;
        if (quad_edge(a, c, sy, &h)) hits[count++] = h;
        if (quad_edge(b, c, sy, &h)) hits[count++] = h;
        if (count < 2) continue;
        QuadVert left = hits[0], right = hits[1];
        if (right.x < left.x) { QuadVert t = left; left = right; right = t; }
        if (right.x - left.x < 0.01f) continue;
        int x_start = (int)ceilf(left.x - 0.5f);
        int x_end = (int)floorf(right.x - 0.5f);
        if (x_start < 0) x_start = 0;
        if (x_end >= UI_WIDTH) x_end = UI_WIDTH - 1;
        for (int x = x_start; x <= x_end; x++) {
            float sx = (float)x + 0.5f;
            float span = right.x - left.x;
            float t = (sx - left.x) / span;
            float coverage = 1.0f;
            if (t < 0.0f || t > 1.0f) continue;
            float edge = (float)x - (left.x - 0.5f);
            if (edge < 1.0f) coverage *= edge;
            float edge2 = (right.x + 0.5f) - (float)x;
            if (edge2 < 1.0f) coverage *= edge2;
            float w = left.w + (right.w - left.w) * t;
            if (w <= 0.0001f) continue;
            float u = (left.u + (right.u - left.u) * t) / w;
            float v = (left.v + (right.v - left.v) * t) / w;
            if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f) continue;
            float fx = u * (float)(iw - 1);
            float fy = v * (float)(ih - 1);
            int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
            float tx = fx - (float)x0, ty = fy - (float)y0;
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            if (x0 >= iw - 1) x0 = iw - 1;
            if (y0 >= ih - 1) y0 = ih - 1;
            int x1 = x0 + 1 < iw ? x0 + 1 : x0;
            int y1 = y0 + 1 < ih ? y0 + 1 : y0;
            const u32 c00 = pixels[y0 * iw + x0];
            const u32 c10 = pixels[y0 * iw + x1];
            const u32 c01 = pixels[y1 * iw + x0];
            const u32 c11 = pixels[y1 * iw + x1];
            float b0 = (float)(c00 & 0xffu) * (1.0f - tx) + (float)(c10 & 0xffu) * tx;
            float b1 = (float)(c01 & 0xffu) * (1.0f - tx) + (float)(c11 & 0xffu) * tx;
            float g0 = (float)((c00 >> 8) & 0xffu) * (1.0f - tx) + (float)((c10 >> 8) & 0xffu) * tx;
            float g1 = (float)((c01 >> 8) & 0xffu) * (1.0f - tx) + (float)((c11 >> 8) & 0xffu) * tx;
            float r0 = (float)((c00 >> 16) & 0xffu) * (1.0f - tx) + (float)((c10 >> 16) & 0xffu) * tx;
            float r1 = (float)((c01 >> 16) & 0xffu) * (1.0f - tx) + (float)((c11 >> 16) & 0xffu) * tx;
            unsigned alpha = (unsigned)(((c00 >> 24) & 0xffu) * (1.0f - tx) * (1.0f - ty) +
                                        ((c10 >> 24) & 0xffu) * tx * (1.0f - ty) +
                                        ((c01 >> 24) & 0xffu) * (1.0f - tx) * ty +
                                        ((c11 >> 24) & 0xffu) * tx * ty);
            unsigned r = (unsigned)((r0 * (1.0f - ty) + r1 * ty) * shade);
            unsigned g = (unsigned)((g0 * (1.0f - ty) + g1 * ty) * shade);
            unsigned b = (unsigned)((b0 * (1.0f - ty) + b1 * ty) * shade);
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            blend_cov(ui, x, y, RGBA8(r, g, b, alpha), coverage);
        }
    }
}

void ui_image_quad(Ui* ui, const float corners[4][2], const float depth[4],
                   const u32* pixels, int iw, int ih,
                   float u0, float v0, float u1, float v1, float shade) {
    if (!ui || !pixels || iw <= 0 || ih <= 0) return;
    QuadVert q[4];
    for (int i = 0; i < 4; i++)
        q[i] = quad_vert(corners[i], depth[i], i == 0 || i == 3 ? u0 : u1,
                         i < 2 ? v0 : v1);
    ui_quad_tri(ui, q[0], q[1], q[2], pixels, iw, ih, shade);
    ui_quad_tri(ui, q[0], q[2], q[3], pixels, iw, ih, shade);
}

int ui_load_image_memory(const unsigned char* data, size_t length, u32** pixels, int* width, int* height) {
    *pixels=NULL;*width=0;*height=0;
    int w=0,h=0,c=0;
    if(!data||!length||length>4u*1024u*1024u||!stbi_info_from_memory(data,(int)length,&w,&h,&c)||w<=0||h<=0||w>2048||h>2048)return -1;
    unsigned char* decoded=stbi_load_from_memory(data,(int)length,&w,&h,&c,4);
    if(!decoded)return -1;
    u32* out=malloc((size_t)w*h*sizeof(u32));
    if(!out){stbi_image_free(decoded);return -1;}
    for(int i=0;i<w*h;i++)out[i]=RGBA8(decoded[4*i],decoded[4*i+1],decoded[4*i+2],decoded[4*i+3]);
    stbi_image_free(decoded);*pixels=out;*width=w;*height=h;return 0;
}

int ui_load_image(const char* path, u32** pixels, int* width, int* height) {
    *pixels = NULL;
    *width = 0;
    *height = 0;
    struct stat status;
    if (stat(path, &status) != 0 || status.st_size > 8 * 1024 * 1024)
        return -1;
    int image_width = 0;
    int image_height = 0;
    int channels = 0;
    if (!stbi_info(path, &image_width, &image_height, &channels))
        return -1;
    if (image_width <= 0 || image_height <= 0 ||
        image_width > 2048 || image_height > 2048)
        return -1;
    unsigned char* decoded = stbi_load(path, &image_width, &image_height, &channels, 4);
    if (!decoded)
        return -1;
    u32* output = malloc((size_t)image_width * (size_t)image_height * sizeof(u32));
    if (!output) {
        stbi_image_free(decoded);
        return -1;
    }
    for (int i = 0; i < image_width * image_height; i++) {
        output[i] = RGBA8(decoded[i * 4 + 0], decoded[i * 4 + 1],
                          decoded[i * 4 + 2], decoded[i * 4 + 3]);
    }
    stbi_image_free(decoded);
    *pixels = output;
    *width = image_width;
    *height = image_height;
    return 0;
}

/* Static original Orbit shader artwork — exact geometry on the framebuffer path. */
void ui_orbit_art(Ui*ui,int x,int y,int w,int h,int radius,float phase,u32 top,u32 bottom){
    int hero=phase<.5f?0:w==739&&h==157?2:1;
    if(!orbit_pixels[hero]){
        int n;
        const unsigned char*art=hero==2?orbit_settings_jpg:hero?orbit_hero_jpg:orbit_bg_jpg;
        int length=hero==2?sizeof orbit_settings_jpg:hero?sizeof orbit_hero_jpg:sizeof orbit_bg_jpg;
        orbit_pixels[hero]=stbi_load_from_memory(art,length,&orbit_w[hero],&orbit_h[hero],&n,4);
    }
    if(orbit_pixels[hero])ui_image_rounded(ui,x,y,w,h,radius,(const u32*)orbit_pixels[hero],orbit_w[hero],orbit_h[hero]);
    else ui_fill_gradient(ui,x,y,w,h,radius,top,bottom);
}
