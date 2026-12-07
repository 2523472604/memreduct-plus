// Mem Reduct+ Modern UI & CPU Monitor Extension
// Pure Win32 + dynamic GDI+ Flat API (ultra-lightweight, zero core logic changes)

#include "ui_modern.h"
#include "rapp.h"

#define UI_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define UI_MAX(a, b) (((a) > (b)) ? (a) : (b))

// ---------------------------------------------------------------------------
// Dynamic GDI+ Flat API (pure C, prefixed fn_* to avoid Win32 GDI macro clashes)
// ---------------------------------------------------------------------------

typedef INT GpStatus;
typedef UINT32 GpARGB;
typedef VOID GpGraphics;
typedef VOID GpPen;
typedef VOID GpSolidFill;
typedef VOID GpPath;

#define GP_OK 0
#define GP_UNIT_PIXEL 2
#define GP_SMOOTHING_ANTIALIAS 4
#define GP_LINECAP_ROUND 2
#define GP_FILLMODE_ALTERNATE 0
#define GP_COMBINEMODE_REPLACE 0

typedef struct _GP_STARTUP_INPUT
{
	UINT32 GdiplusVersion;
	PVOID DebugEventCallback;
	BOOL SuppressBackgroundThread;
	BOOL SuppressExternalCodecs;
} GP_STARTUP_INPUT;

typedef GpStatus (WINAPI *PFN_GdiplusStartup)(ULONG_PTR*, const GP_STARTUP_INPUT*, PVOID);
typedef VOID (WINAPI *PFN_GdiplusShutdown)(ULONG_PTR);
typedef GpStatus (WINAPI *PFN_GdipCreateFromHDC)(HDC, GpGraphics**);
typedef GpStatus (WINAPI *PFN_GdipDeleteGraphics)(GpGraphics*);
typedef GpStatus (WINAPI *PFN_GdipSetSmoothingMode)(GpGraphics*, INT);
typedef GpStatus (WINAPI *PFN_GdipCreatePen1)(GpARGB, FLOAT, INT, GpPen**);
typedef GpStatus (WINAPI *PFN_GdipDeletePen)(GpPen*);
typedef GpStatus (WINAPI *PFN_GdipSetPenStartCap)(GpPen*, INT);
typedef GpStatus (WINAPI *PFN_GdipSetPenEndCap)(GpPen*, INT);
typedef GpStatus (WINAPI *PFN_GdipCreateSolidFill)(GpARGB, GpSolidFill**);
typedef GpStatus (WINAPI *PFN_GdipDeleteBrush)(PVOID);
typedef GpStatus (WINAPI *PFN_GdipDrawArc)(GpGraphics*, GpPen*, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipDrawEllipse)(GpGraphics*, GpPen*, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipFillEllipse)(GpGraphics*, PVOID, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipDrawLine)(GpGraphics*, GpPen*, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipCreatePath)(INT, GpPath**);
typedef GpStatus (WINAPI *PFN_GdipDeletePath)(GpPath*);
typedef GpStatus (WINAPI *PFN_GdipAddPathArc)(GpPath*, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipAddPathLine)(GpPath*, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipClosePathFigure)(GpPath*);
typedef GpStatus (WINAPI *PFN_GdipFillPath)(GpGraphics*, PVOID, GpPath*);
typedef GpStatus (WINAPI *PFN_GdipDrawPath)(GpGraphics*, GpPen*, GpPath*);
typedef GpStatus (WINAPI *PFN_GdipSetClipPath)(GpGraphics*, GpPath*, INT);
typedef GpStatus (WINAPI *PFN_GdipResetClip)(GpGraphics*);

typedef struct _GP_API
{
	HMODULE hmod;
	ULONG_PTR token;
	BOOLEAN ready;

	PFN_GdiplusStartup fn_Startup;
	PFN_GdiplusShutdown fn_Shutdown;
	PFN_GdipCreateFromHDC fn_CreateFromHDC;
	PFN_GdipDeleteGraphics fn_DeleteGraphics;
	PFN_GdipSetSmoothingMode fn_SetSmoothingMode;
	PFN_GdipCreatePen1 fn_CreatePen1;
	PFN_GdipDeletePen fn_DeletePen;
	PFN_GdipSetPenStartCap fn_SetPenStartCap;
	PFN_GdipSetPenEndCap fn_SetPenEndCap;
	PFN_GdipCreateSolidFill fn_CreateSolidFill;
	PFN_GdipDeleteBrush fn_DeleteBrush;
	PFN_GdipDrawArc fn_DrawArc;
	PFN_GdipDrawEllipse fn_DrawEllipse;
	PFN_GdipFillEllipse fn_FillEllipse;
	PFN_GdipDrawLine fn_DrawLine;
	PFN_GdipCreatePath fn_CreatePath;
	PFN_GdipDeletePath fn_DeletePath;
	PFN_GdipAddPathArc fn_AddPathArc;
	PFN_GdipAddPathLine fn_AddPathLine;
	PFN_GdipClosePathFigure fn_ClosePathFigure;
	PFN_GdipFillPath fn_FillPath;
	PFN_GdipDrawPath fn_DrawPath;
	PFN_GdipSetClipPath fn_SetClipPath;
	PFN_GdipResetClip fn_ResetClip;
} GP_API;

// ---------------------------------------------------------------------------
// Cleanup Region Descriptors (mapped 1:1 to Mem Reduct v3.5.1 ReductMask2)
// ---------------------------------------------------------------------------

#define UI_REGION_COUNT 7

// Progress & rocket boost animation timings
#define UI_ANIM_MS        110	// duration of one stage advance
#define UI_ANIM_LAUNCH_MS 230	// final afterburner sprint off the right edge
#define UI_ANIM_FADE_MS   220	// busy -> done emerald sweep & shimmer
#define UI_ANIM_FRAME_MS  10

typedef struct _UI_REGION_ITEM
{
	ULONG mask;
	ULONG mutex_mask;
	LPCWSTR label;
	BOOLEAN requires_confirm;
	BOOLEAN min_win81;
	BOOLEAN min_win10;
} UI_REGION_ITEM;

static const UI_REGION_ITEM g_regions[UI_REGION_COUNT] = {
	{ REDUCT_WORKING_SET,           0,                             L"\u5DE5\u4F5C\u96C6",                                     FALSE, FALSE, FALSE },
	{ REDUCT_SYSTEM_WORKING_SET,    0,                             L"\u7CFB\u7EDF\u5DE5\u4F5C\u96C6 / \u6587\u4EF6\u7F13\u5B58", FALSE, FALSE, FALSE },
	{ REDUCT_STANDBY_PRIORITY0_LIST, REDUCT_STANDBY_LIST,          L"\u5907\u7528\u5217\u8868(\u65E0\u4F18\u5148\u7EA7)",     FALSE, FALSE, FALSE },
	{ REDUCT_STANDBY_LIST,          REDUCT_STANDBY_PRIORITY0_LIST, L"\u5907\u7528\u5217\u8868*",                              TRUE,  FALSE, FALSE },
	{ REDUCT_MODIFIED_LIST,         0,                             L"\u5DF2\u4FEE\u6539\u9875\u9762\u5217\u8868*",            TRUE,  FALSE, FALSE },
	{ REDUCT_REGISTRY_CACHE,        0,                             L"\u6CE8\u518C\u8868\u7F13\u5B58",                         FALSE, TRUE,  FALSE },
	{ REDUCT_COMBINE_MEMORY_LISTS,  0,                             L"\u5408\u5E76\u5185\u5B58\u5217\u8868",                   FALSE, FALSE, TRUE  }
};

// ---------------------------------------------------------------------------
// Clean Button State
// ---------------------------------------------------------------------------

typedef enum _UI_CLEAN_STATE
{
	UI_CLEAN_IDLE = 0,
	UI_CLEAN_BUSY = 1,
	UI_CLEAN_DONE = 2
} UI_CLEAN_STATE;

// ---------------------------------------------------------------------------
// Module State
// ---------------------------------------------------------------------------

typedef struct _UI_STATE
{
	GP_API gp;
	HWND hwnd_main;

	// CPU sampling state
	ULONG64 prev_idle;
	ULONG64 prev_kernel;
	ULONG64 prev_user;
	BOOLEAN cpu_initialized;
	ULONG cpu_percent;

	// Cached latest memory info & thresholds
	R_MEMORY_INFO mem_info;
	ULONG warn_level;
	ULONG danger_level;

	// Clean button status feedback
	UI_CLEAN_STATE clean_state;
	WCHAR clean_status_text[64];
	ULONG clean_stage;
	ULONG clean_stage_total;
	FLOAT line_frac;		// currently displayed progress (0..1 stages, >1 turbo launch-off)
	FLOAT done_fade;		// busy -> done color fade (0..1)
	FLOAT rocket_boost;		// instantaneous thrust intensity (drives flame, glow & speed lines)
	BOOLEAN rocket_launching;	// TRUE during final afterburner sprint off the right edge
	ULONG anim_tick;		// frame counter for flame pulse, sparks & wind streaks

	// Cached GDI resources (recreated only on size / dpi change)
	HDC mem_dc;
	HBITMAP mem_bmp;
	HGDIOBJ mem_old_bmp;
	LONG mem_w;
	LONG mem_h;
	HFONT f_card_title;
	HFONT f_pct;
	HFONT f_sub;
	HFONT f_sec;
	HFONT f_hint;
	HFONT f_cb;
	HFONT f_btn;
	INT font_dpi;

	// Last painted metrics, used to skip redundant repaints
	R_MEMORY_INFO last_info;
	ULONG last_cpu;
	BOOLEAN last_valid;
	ULONG last_mask;

	// Main window hit-test rectangles
	RECT region_rects[UI_REGION_COUNT];
	RECT clean_btn_rect;
	RECT gear_rect;
	INT hover_region;
	BOOLEAN hover_clean_btn;
	BOOLEAN hover_gear;
	BOOLEAN tracking_mouse;
	BOOLEAN has_focus;
} UI_STATE;

static UI_STATE g_ui = {0};

// ---------------------------------------------------------------------------
// Color & GDI+ Drawing Helpers
// ---------------------------------------------------------------------------

static GpARGB _ui_argb (
	_In_ BYTE alpha,
	_In_ COLORREF cr
)
{
	return ((GpARGB)alpha << 24) |
		((GpARGB)GetRValue (cr) << 16) |
		((GpARGB)GetGValue (cr) << 8) |
		((GpARGB)GetBValue (cr));
}

// Blend "top" over "base" with the given ratio (0..1), opaque result.
static COLORREF _ui_blend (
	_In_ COLORREF top_clr,
	_In_ COLORREF base_clr,
	_In_ FLOAT ratio
)
{
	INT r = (INT)GetRValue (base_clr) + (INT)(((FLOAT)GetRValue (top_clr) - (FLOAT)GetRValue (base_clr)) * ratio);
	INT g = (INT)GetGValue (base_clr) + (INT)(((FLOAT)GetGValue (top_clr) - (FLOAT)GetGValue (base_clr)) * ratio);
	INT b = (INT)GetBValue (base_clr) + (INT)(((FLOAT)GetBValue (top_clr) - (FLOAT)GetBValue (base_clr)) * ratio);

	return RGB ((BYTE)r, (BYTE)g, (BYTE)b);
}

static COLORREF _ui_ram_color (
	_In_ ULONG pct,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
)
{
	if (pct >= danger_level)
		return RGB (0xEF, 0x44, 0x44);

	if (pct >= warn_level)
		return RGB (0xF5, 0x9E, 0x0B);

	return RGB (0x3B, 0x82, 0xF6);
}

static COLORREF _ui_vmem_color (
	_In_ ULONG pct,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
)
{
	if (pct >= danger_level)
		return RGB (0xEF, 0x44, 0x44);

	if (pct >= warn_level)
		return RGB (0xF5, 0x9E, 0x0B);

	return RGB (0x8B, 0x5C, 0xF6);
}

static COLORREF _ui_cpu_color (
	_In_ ULONG pct
)
{
	if (pct >= 85)
		return RGB (0xEF, 0x44, 0x44);

	if (pct >= 65)
		return RGB (0xF9, 0x73, 0x16);

	return RGB (0x0E, 0xA5, 0xE9);
}

static VOID _ui_gp_init (
	VOID
)
{
	GP_STARTUP_INPUT input = {0};

	if (g_ui.gp.ready)
		return;

	g_ui.gp.hmod = LoadLibraryW (L"gdiplus.dll");

	if (!g_ui.gp.hmod)
		return;

	g_ui.gp.fn_Startup = (PFN_GdiplusStartup)GetProcAddress (g_ui.gp.hmod, "GdiplusStartup");
	g_ui.gp.fn_Shutdown = (PFN_GdiplusShutdown)GetProcAddress (g_ui.gp.hmod, "GdiplusShutdown");
	g_ui.gp.fn_CreateFromHDC = (PFN_GdipCreateFromHDC)GetProcAddress (g_ui.gp.hmod, "GdipCreateFromHDC");
	g_ui.gp.fn_DeleteGraphics = (PFN_GdipDeleteGraphics)GetProcAddress (g_ui.gp.hmod, "GdipDeleteGraphics");
	g_ui.gp.fn_SetSmoothingMode = (PFN_GdipSetSmoothingMode)GetProcAddress (g_ui.gp.hmod, "GdipSetSmoothingMode");
	g_ui.gp.fn_CreatePen1 = (PFN_GdipCreatePen1)GetProcAddress (g_ui.gp.hmod, "GdipCreatePen1");
	g_ui.gp.fn_DeletePen = (PFN_GdipDeletePen)GetProcAddress (g_ui.gp.hmod, "GdipDeletePen");
	g_ui.gp.fn_SetPenStartCap = (PFN_GdipSetPenStartCap)GetProcAddress (g_ui.gp.hmod, "GdipSetPenStartCap");
	g_ui.gp.fn_SetPenEndCap = (PFN_GdipSetPenEndCap)GetProcAddress (g_ui.gp.hmod, "GdipSetPenEndCap");
	g_ui.gp.fn_CreateSolidFill = (PFN_GdipCreateSolidFill)GetProcAddress (g_ui.gp.hmod, "GdipCreateSolidFill");
	g_ui.gp.fn_DeleteBrush = (PFN_GdipDeleteBrush)GetProcAddress (g_ui.gp.hmod, "GdipDeleteBrush");
	g_ui.gp.fn_DrawArc = (PFN_GdipDrawArc)GetProcAddress (g_ui.gp.hmod, "GdipDrawArc");
	g_ui.gp.fn_DrawEllipse = (PFN_GdipDrawEllipse)GetProcAddress (g_ui.gp.hmod, "GdipDrawEllipse");
	g_ui.gp.fn_FillEllipse = (PFN_GdipFillEllipse)GetProcAddress (g_ui.gp.hmod, "GdipFillEllipse");
	g_ui.gp.fn_DrawLine = (PFN_GdipDrawLine)GetProcAddress (g_ui.gp.hmod, "GdipDrawLine");
	g_ui.gp.fn_CreatePath = (PFN_GdipCreatePath)GetProcAddress (g_ui.gp.hmod, "GdipCreatePath");
	g_ui.gp.fn_DeletePath = (PFN_GdipDeletePath)GetProcAddress (g_ui.gp.hmod, "GdipDeletePath");
	g_ui.gp.fn_AddPathArc = (PFN_GdipAddPathArc)GetProcAddress (g_ui.gp.hmod, "GdipAddPathArc");
	g_ui.gp.fn_AddPathLine = (PFN_GdipAddPathLine)GetProcAddress (g_ui.gp.hmod, "GdipAddPathLine");
	g_ui.gp.fn_ClosePathFigure = (PFN_GdipClosePathFigure)GetProcAddress (g_ui.gp.hmod, "GdipClosePathFigure");
	g_ui.gp.fn_FillPath = (PFN_GdipFillPath)GetProcAddress (g_ui.gp.hmod, "GdipFillPath");
	g_ui.gp.fn_DrawPath = (PFN_GdipDrawPath)GetProcAddress (g_ui.gp.hmod, "GdipDrawPath");
	g_ui.gp.fn_SetClipPath = (PFN_GdipSetClipPath)GetProcAddress (g_ui.gp.hmod, "GdipSetClipPath");
	g_ui.gp.fn_ResetClip = (PFN_GdipResetClip)GetProcAddress (g_ui.gp.hmod, "GdipResetClip");

	if (!g_ui.gp.fn_Startup || !g_ui.gp.fn_CreateFromHDC || !g_ui.gp.fn_DrawArc || !g_ui.gp.fn_CreatePath || !g_ui.gp.fn_FillPath)
		return;

	input.GdiplusVersion = 1;

	if (g_ui.gp.fn_Startup (&g_ui.gp.token, &input, NULL) == GP_OK)
		g_ui.gp.ready = TRUE;
}

static VOID _ui_gp_round_rect (
	_In_ GpGraphics* graphics,
	_In_ FLOAT x,
	_In_ FLOAT y,
	_In_ FLOAT w,
	_In_ FLOAT h,
	_In_ FLOAT radius,
	_In_ GpARGB fill_argb,
	_In_ GpARGB border_argb,
	_In_ FLOAT border_width
)
{
	GpPath* path = NULL;
	GpSolidFill* brush = NULL;
	GpPen* pen = NULL;
	FLOAT d;

	if (!g_ui.gp.ready || !graphics || w <= 1.0f || h <= 1.0f)
		return;

	d = radius * 2.0f;

	if (d > w)
		d = w;

	if (d > h)
		d = h;

	if (g_ui.gp.fn_CreatePath (GP_FILLMODE_ALTERNATE, &path) != GP_OK || !path)
		return;

	if (d < 0.5f)
	{
		g_ui.gp.fn_AddPathLine (path, x, y, x + w, y);
		g_ui.gp.fn_AddPathLine (path, x + w, y, x + w, y + h);
		g_ui.gp.fn_AddPathLine (path, x + w, y + h, x, y + h);
		g_ui.gp.fn_AddPathLine (path, x, y + h, x, y);
		g_ui.gp.fn_ClosePathFigure (path);
	}
	else
	{
		g_ui.gp.fn_AddPathArc (path, x, y, d, d, 180.0f, 90.0f);
		g_ui.gp.fn_AddPathArc (path, x + w - d, y, d, d, 270.0f, 90.0f);
		g_ui.gp.fn_AddPathArc (path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
		g_ui.gp.fn_AddPathArc (path, x, y + h - d, d, d, 90.0f, 90.0f);
		g_ui.gp.fn_ClosePathFigure (path);
	}

	if ((fill_argb >> 24) > 0)
	{
		if (g_ui.gp.fn_CreateSolidFill (fill_argb, &brush) == GP_OK && brush)
		{
			g_ui.gp.fn_FillPath (graphics, brush, path);
			g_ui.gp.fn_DeleteBrush (brush);
		}
	}

	if ((border_argb >> 24) > 0 && border_width > 0.0f)
	{
		if (g_ui.gp.fn_CreatePen1 (border_argb, border_width, GP_UNIT_PIXEL, &pen) == GP_OK && pen)
		{
			g_ui.gp.fn_DrawPath (graphics, pen, path);
			g_ui.gp.fn_DeletePen (pen);
		}
	}

	g_ui.gp.fn_DeletePath (path);
}

// Clip subsequent GDI+ draws strictly inside a rounded rectangle so the boost
// sweep, speed streaks, and launching rocket never poke past the button border.
static BOOLEAN _ui_gp_clip_round_rect (
	_In_ GpGraphics* graphics,
	_In_ FLOAT x,
	_In_ FLOAT y,
	_In_ FLOAT w,
	_In_ FLOAT h,
	_In_ FLOAT radius
)
{
	GpPath* path = NULL;
	FLOAT d;
	BOOLEAN ok = FALSE;

	if (!g_ui.gp.ready || !graphics || !g_ui.gp.fn_SetClipPath || !g_ui.gp.fn_ResetClip || w <= 1.0f || h <= 1.0f)
		return FALSE;

	d = radius * 2.0f;

	if (d > w)
		d = w;

	if (d > h)
		d = h;

	if (g_ui.gp.fn_CreatePath (GP_FILLMODE_ALTERNATE, &path) != GP_OK || !path)
		return FALSE;

	g_ui.gp.fn_AddPathArc (path, x, y, d, d, 180.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x + w - d, y, d, d, 270.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x, y + h - d, d, d, 90.0f, 90.0f);
	g_ui.gp.fn_ClosePathFigure (path);

	if (g_ui.gp.fn_SetClipPath (graphics, path, GP_COMBINEMODE_REPLACE) == GP_OK)
		ok = TRUE;

	g_ui.gp.fn_DeletePath (path);
	return ok;
}

static VOID _ui_gp_fill_circle (
	_In_ GpGraphics* graphics,
	_In_ FLOAT cx,
	_In_ FLOAT cy,
	_In_ FLOAT r,
	_In_ GpARGB fill_argb
)
{
	GpSolidFill* brush = NULL;

	if (!graphics || r <= 0.3f || (fill_argb >> 24) == 0 || !g_ui.gp.fn_FillEllipse || !g_ui.gp.fn_CreateSolidFill)
		return;

	if (g_ui.gp.fn_CreateSolidFill (fill_argb, &brush) == GP_OK && brush)
	{
		g_ui.gp.fn_FillEllipse (graphics, brush, cx - r, cy - r, r * 2.0f, r * 2.0f);
		g_ui.gp.fn_DeleteBrush (brush);
	}
}

// Rotate one point around (ox, oy); used for subtle pitch-up during turbo boost.
static VOID _ui_gp_rotate (
	_In_ FLOAT ox,
	_In_ FLOAT oy,
	_In_ FLOAT ca,
	_In_ FLOAT sa,
	_Inout_ FLOAT* px,
	_Inout_ FLOAT* py
)
{
	FLOAT dx = *px - ox;
	FLOAT dy = *py - oy;

	*px = ox + dx * ca - dy * sa;
	*py = oy + dx * sa + dy * ca;
}

// Fill a closed polygon (optionally stroked) built from a rotated point ring.
static VOID _ui_gp_poly (
	_In_ GpGraphics* graphics,
	_In_ FLOAT ox,
	_In_ FLOAT oy,
	_In_ FLOAT ca,
	_In_ FLOAT sa,
	_Inout_ FLOAT* px,
	_Inout_ FLOAT* py,
	_In_ INT count,
	_In_ GpARGB fill_argb,
	_In_ GpARGB edge_argb,
	_In_ FLOAT edge_w
)
{
	GpPath* path = NULL;
	GpSolidFill* brush = NULL;
	GpPen* pen = NULL;
	INT i;

	if (!graphics || count < 3 || !g_ui.gp.fn_CreatePath || !g_ui.gp.fn_AddPathLine || !g_ui.gp.fn_FillPath)
		return;

	for (i = 0; i < count; i++)
		_ui_gp_rotate (ox, oy, ca, sa, &px[i], &py[i]);

	if (g_ui.gp.fn_CreatePath (GP_FILLMODE_ALTERNATE, &path) != GP_OK || !path)
		return;

	for (i = 0; i < count - 1; i++)
		g_ui.gp.fn_AddPathLine (path, px[i], py[i], px[i + 1], py[i + 1]);

	g_ui.gp.fn_AddPathLine (path, px[count - 1], py[count - 1], px[0], py[0]);
	g_ui.gp.fn_ClosePathFigure (path);

	if ((fill_argb >> 24) > 0 && g_ui.gp.fn_CreateSolidFill (fill_argb, &brush) == GP_OK && brush)
	{
		g_ui.gp.fn_FillPath (graphics, brush, path);
		g_ui.gp.fn_DeleteBrush (brush);
	}

	if ((edge_argb >> 24) > 0 && edge_w > 0.0f && g_ui.gp.fn_CreatePen1 && g_ui.gp.fn_DrawPath)
	{
		if (g_ui.gp.fn_CreatePen1 (edge_argb, edge_w, GP_UNIT_PIXEL, &pen) == GP_OK && pen)
		{
			g_ui.gp.fn_DrawPath (graphics, pen, path);
			g_ui.gp.fn_DeletePen (pen);
		}
	}

	g_ui.gp.fn_DeletePath (path);
}

// Sleek horizontal aerodynamic rocket riding the lower boost rail:
//   - flies horizontally (0 deg) while cruising so it never clips text or borders,
//     and pitches up subtly (-4 deg) during the final turbo sprint
//   - multi-layer plasma exhaust + trailing spark particles scale with boost
//   - coral-orange swept fins & nose cone + pure white fuselage + cyan porthole
static VOID _ui_gp_rocket (
	_In_ GpGraphics* graphics,
	_In_ FLOAT nose_x,
	_In_ FLOAT cy,
	_In_ INT dpi,
	_In_ ULONG tick,
	_In_ FLOAT boost,
	_In_ BOOLEAN launching,
	_In_ GpARGB edge_argb
)
{
	static const FLOAT pulse_lut[6] = { 0.84f, 0.96f, 1.08f, 0.94f, 0.80f, 0.90f };
	FLOAT ca = launching ? 0.9976f : 1.0f;		// cos(-4 deg) on launch, horizontal on cruise
	FLOAT sa = launching ? -0.0698f : 0.0f;		// sin(-4 deg)
	FLOAT half_h = (FLOAT)_r_dc_getdpi (32, dpi) * 0.1f;	// ~3.2dp half-height (total fin span ~10.8dp)
	FLOAT body_len = (FLOAT)_r_dc_getdpi (16, dpi);
	FLOAT nose_len = (FLOAT)_r_dc_getdpi (45, dpi) * 0.1f;
	FLOAT nozzle_len = (FLOAT)_r_dc_getdpi (20, dpi) * 0.1f;
	FLOAT tail_x = nose_x - body_len;
	FLOAT nozzle_x = tail_x - nozzle_len;
	FLOAT pulse = pulse_lut[tick % 6];
	FLOAT flame_len = ((FLOAT)_r_dc_getdpi (11, dpi) + (FLOAT)_r_dc_getdpi (13, dpi) * boost) * pulse;
	FLOAT ox = tail_x + body_len * 0.45f;
	FLOAT px[7], py[7];
	FLOAT win_cx, win_cy, win_r;
	INT k;

	if (!graphics || !g_ui.gp.fn_CreatePath || !g_ui.gp.fn_AddPathLine || !g_ui.gp.fn_FillPath)
		return;

	// 1. trailing exhaust sparks (4 small dots streaming backward behind the flame)
	for (k = 0; k < 4; k++)
	{
		ULONG phase = (tick + (ULONG)(k * 3)) % 12;
		FLOAT dist = flame_len * 0.55f + (FLOAT)phase * ((FLOAT)_r_dc_getdpi (22, dpi) * 0.1f) * (0.7f + boost * 0.5f);
		FLOAT drift = ((k % 2 == 0) ? -1.0f : 1.0f) * half_h * (0.18f + 0.06f * (FLOAT)(phase % 4));
		FLOAT sx = nozzle_x - dist;
		FLOAT sy = cy + drift;
		FLOAT sr = ((FLOAT)_r_dc_getdpi (16, dpi) * 0.1f) * (1.0f - (FLOAT)phase / 14.0f);
		BYTE sa_alpha = (BYTE)(195 - (INT)phase * 14);
		COLORREF s_clr = (k < 2) ? RGB (0xFD, 0xE0, 0x47) : RGB (0x38, 0xBD, 0xF8);

		_ui_gp_rotate (ox, cy, ca, sa, &sx, &sy);
		_ui_gp_fill_circle (graphics, sx, sy, sr, _ui_argb (sa_alpha, s_clr));
	}

	// 2. three-layer afterburner thruster flame (outer orange glow -> amber -> white-hot core)
	px[0] = nozzle_x + 0.5f;         py[0] = cy - half_h * 0.68f;
	px[1] = nozzle_x - flame_len * 0.35f; py[1] = cy - half_h * 0.48f;
	px[2] = nozzle_x - flame_len;    py[2] = cy;
	px[3] = nozzle_x - flame_len * 0.35f; py[3] = cy + half_h * 0.48f;
	px[4] = nozzle_x + 0.5f;         py[4] = cy + half_h * 0.68f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 5, _ui_argb (launching ? 215 : 175, RGB (0xFF, 0x6B, 0x1A)), 0, 0.0f);

	px[0] = nozzle_x + 0.5f;         py[0] = cy - half_h * 0.46f;
	px[1] = nozzle_x - flame_len * 0.70f; py[1] = cy;
	px[2] = nozzle_x + 0.5f;         py[2] = cy + half_h * 0.46f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 3, _ui_argb (240, RGB (0xFF, 0xB8, 0x2E)), 0, 0.0f);

	px[0] = nozzle_x + 0.5f;         py[0] = cy - half_h * 0.26f;
	px[1] = nozzle_x - flame_len * 0.40f; py[1] = cy;
	px[2] = nozzle_x + 0.5f;         py[2] = cy + half_h * 0.26f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 3, _ui_argb (255, RGB (0xFF, 0xFA, 0xDC)), 0, 0.0f);

	// 3. swept aerodynamic fins (coral-orange accent, drawn behind the fuselage)
	px[0] = tail_x + body_len * 0.32f; py[0] = cy - half_h * 0.78f;
	px[1] = tail_x - half_h * 0.75f;   py[1] = cy - half_h * 1.72f;
	px[2] = tail_x - half_h * 0.22f;   py[2] = cy - half_h * 0.70f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 3, _ui_argb (255, RGB (0xF9, 0x73, 0x16)), edge_argb, 0.8f);

	px[0] = tail_x + body_len * 0.32f; py[0] = cy + half_h * 0.78f;
	px[1] = tail_x - half_h * 0.75f;   py[1] = cy + half_h * 1.72f;
	px[2] = tail_x - half_h * 0.22f;   py[2] = cy + half_h * 0.70f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 3, _ui_argb (255, RGB (0xF9, 0x73, 0x16)), edge_argb, 0.8f);

	// 4. engine nozzle bell
	px[0] = tail_x + 0.5f; py[0] = cy - half_h * 0.58f;
	px[1] = nozzle_x;      py[1] = cy - half_h * 0.76f;
	px[2] = nozzle_x;      py[2] = cy + half_h * 0.76f;
	px[3] = tail_x + 0.5f; py[3] = cy + half_h * 0.58f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 4, _ui_argb (255, RGB (0x33, 0x41, 0x55)), 0, 0.0f);

	// 5. streamlined pure-white symmetric fuselage (7-point capsule)
	px[0] = nose_x;                    py[0] = cy;
	px[1] = nose_x - nose_len;         py[1] = cy - half_h * 0.88f;
	px[2] = tail_x + body_len * 0.22f; py[2] = cy - half_h;
	px[3] = tail_x;                    py[3] = cy - half_h * 0.72f;
	px[4] = tail_x;                    py[4] = cy + half_h * 0.72f;
	px[5] = tail_x + body_len * 0.22f; py[5] = cy + half_h;
	px[6] = nose_x - nose_len;         py[6] = cy + half_h * 0.88f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 7, _ui_argb (255, RGB (0xFF, 0xFF, 0xFF)), edge_argb, 0.8f);

	// 6. coral-orange nose cone tip (instant visual recognition at small DPI)
	px[0] = nose_x;                       py[0] = cy;
	px[1] = nose_x - nose_len * 0.82f;    py[1] = cy - half_h * 0.74f;
	px[2] = nose_x - nose_len * 0.82f;    py[2] = cy + half_h * 0.74f;
	_ui_gp_poly (graphics, ox, cy, ca, sa, px, py, 3, _ui_argb (255, RGB (0xF9, 0x73, 0x16)), 0, 0.0f);

	// 7. glowing cyan cockpit porthole + specular white glint
	win_r = (FLOAT)_r_dc_getdpi (16, dpi) * 0.1f;
	win_cx = tail_x + body_len * 0.54f;
	win_cy = cy;
	_ui_gp_rotate (ox, cy, ca, sa, &win_cx, &win_cy);
	_ui_gp_fill_circle (graphics, win_cx, win_cy, win_r + 0.7f, _ui_argb (255, RGB (0x1E, 0x3A, 0x8A)));
	_ui_gp_fill_circle (graphics, win_cx, win_cy, win_r, _ui_argb (255, RGB (0x38, 0xBD, 0xF8)));
	_ui_gp_fill_circle (graphics, win_cx + win_r * 0.22f, win_cy - win_r * 0.25f, win_r * 0.34f, _ui_argb (240, RGB (0xFF, 0xFF, 0xFF)));
}

static VOID _ui_gp_ring (
	_In_ GpGraphics* graphics,
	_In_ FLOAT cx,
	_In_ FLOAT cy,
	_In_ FLOAT radius,
	_In_ FLOAT stroke_w,
	_In_ ULONG percent,
	_In_ GpARGB track_argb,
	_In_ GpARGB fill_argb
)
{
	GpPen* pen_track = NULL;
	GpPen* pen_fill = NULL;
	FLOAT x, y, d, sweep;

	if (!g_ui.gp.ready || !graphics || radius <= 2.0f)
		return;

	x = cx - radius;
	y = cy - radius;
	d = radius * 2.0f;

	if (g_ui.gp.fn_CreatePen1 (track_argb, stroke_w, GP_UNIT_PIXEL, &pen_track) == GP_OK && pen_track)
	{
		g_ui.gp.fn_DrawEllipse (graphics, pen_track, x, y, d, d);
		g_ui.gp.fn_DeletePen (pen_track);
	}

	if (percent > 100)
		percent = 100;

	if (percent > 0)
	{
		sweep = (FLOAT)percent * 3.6f;

		if (sweep < 6.0f)
			sweep = 6.0f;

		if (g_ui.gp.fn_CreatePen1 (fill_argb, stroke_w, GP_UNIT_PIXEL, &pen_fill) == GP_OK && pen_fill)
		{
			if (g_ui.gp.fn_SetPenStartCap)
				g_ui.gp.fn_SetPenStartCap (pen_fill, GP_LINECAP_ROUND);

			if (g_ui.gp.fn_SetPenEndCap)
				g_ui.gp.fn_SetPenEndCap (pen_fill, GP_LINECAP_ROUND);

			g_ui.gp.fn_DrawArc (graphics, pen_fill, x, y, d, d, -90.0f, sweep);
			g_ui.gp.fn_DeletePen (pen_fill);
		}
	}
}

static HFONT _ui_create_font (
	_In_ LONG dpi,
	_In_ LONG pt_size,
	_In_ LONG weight
)
{
	LOGFONTW lf = {0};

	lf.lfHeight = -MulDiv (pt_size, dpi, 72);
	lf.lfWeight = weight;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;
	_r_str_copy (lf.lfFaceName, LF_FACESIZE, L"Microsoft YaHei UI");

	return CreateFontIndirectW (&lf);
}

static VOID _ui_draw_text (
	_In_ HDC hdc,
	_In_ HFONT hfont,
	_In_ COLORREF clr,
	_In_ LPCWSTR text,
	_In_ LPCRECT rc,
	_In_ UINT flags
)
{
	HGDIOBJ old_font;
	COLORREF old_clr;
	INT old_bk;
	RECT r = *rc;

	old_font = SelectObject (hdc, hfont);
	old_clr = SetTextColor (hdc, clr);
	old_bk = SetBkMode (hdc, TRANSPARENT);

	DrawTextW (hdc, text, -1, &r, flags | DT_NOPREFIX);

	SetBkMode (hdc, old_bk);
	SetTextColor (hdc, old_clr);
	SelectObject (hdc, old_font);
}

static BOOLEAN _ui_region_is_enabled (
	_In_ INT idx
)
{
	if (!_r_sys_iselevated ())
		return FALSE;

	if (g_regions[idx].min_win81 && _r_sys_isosversionlower (WINDOWS_8_1))
		return FALSE;

	if (g_regions[idx].min_win10 && _r_sys_isosversionlower (WINDOWS_10))
		return FALSE;

	return TRUE;
}

static VOID _ui_format_gb (
	_Out_writes_ (buf_len) LPWSTR buf,
	_In_ ULONG buf_len,
	_In_ ULONG64 bytes
)
{
	DOUBLE gb = (DOUBLE)bytes / (1024.0 * 1024.0 * 1024.0);

	if (gb >= 100.0)
	{
		_r_str_printf (buf, buf_len, L"%.0f GB", gb);
	}
	else if (gb >= 10.0)
	{
		_r_str_printf (buf, buf_len, L"%.1f GB", gb);
	}
	else
	{
		_r_str_printf (buf, buf_len, L"%.2f GB", gb);
	}
}

// ---------------------------------------------------------------------------
// CPU Sampler (GetSystemTimes)
// ---------------------------------------------------------------------------

static ULONG64 _ui_ft_to_u64 (
	_In_ FILETIME ft
)
{
	return ((ULONG64)ft.dwHighDateTime << 32) | (ULONG64)ft.dwLowDateTime;
}

ULONG _ui_update_cpu (
	VOID
)
{
	FILETIME idle_ft, kernel_ft, user_ft;
	ULONG64 idle, kernel, user;
	ULONG64 idle_diff, kernel_diff, user_diff, total_diff;

	if (!GetSystemTimes (&idle_ft, &kernel_ft, &user_ft))
		return g_ui.cpu_percent;

	idle = _ui_ft_to_u64 (idle_ft);
	kernel = _ui_ft_to_u64 (kernel_ft);
	user = _ui_ft_to_u64 (user_ft);

	if (!g_ui.cpu_initialized)
	{
		g_ui.prev_idle = idle;
		g_ui.prev_kernel = kernel;
		g_ui.prev_user = user;
		g_ui.cpu_initialized = TRUE;
		g_ui.cpu_percent = 0;
		return 0;
	}

	idle_diff = idle - g_ui.prev_idle;
	kernel_diff = kernel - g_ui.prev_kernel;
	user_diff = user - g_ui.prev_user;

	g_ui.prev_idle = idle;
	g_ui.prev_kernel = kernel;
	g_ui.prev_user = user;

	total_diff = kernel_diff + user_diff;

	if (total_diff > 0 && total_diff >= idle_diff)
	{
		ULONG pct = (ULONG)(((total_diff - idle_diff) * 100ULL + (total_diff / 2ULL)) / total_diff);

		if (pct > 100)
			pct = 100;

		g_ui.cpu_percent = pct;
	}

	return g_ui.cpu_percent;
}

ULONG _ui_get_cpu (
	VOID
)
{
	return g_ui.cpu_percent;
}

// ---------------------------------------------------------------------------
// Cached drawing resources
// ---------------------------------------------------------------------------

// Create the font set once; recreate only when the dpi changes.
static VOID _ui_fonts_update (
	_In_ INT dpi
)
{
	if (g_ui.font_dpi == dpi && g_ui.f_btn)
		return;

	DeleteObject (g_ui.f_card_title);
	DeleteObject (g_ui.f_pct);
	DeleteObject (g_ui.f_sub);
	DeleteObject (g_ui.f_sec);
	DeleteObject (g_ui.f_hint);
	DeleteObject (g_ui.f_cb);
	DeleteObject (g_ui.f_btn);

	g_ui.f_card_title = _ui_create_font (dpi, 9, FW_SEMIBOLD);
	g_ui.f_pct        = _ui_create_font (dpi, 12, FW_BOLD);
	g_ui.f_sub        = _ui_create_font (dpi, 8, FW_NORMAL);
	g_ui.f_sec        = _ui_create_font (dpi, 9, FW_SEMIBOLD);
	g_ui.f_hint       = _ui_create_font (dpi, 8, FW_NORMAL);
	g_ui.f_cb         = _ui_create_font (dpi, 9, FW_NORMAL);
	g_ui.f_btn        = _ui_create_font (dpi, 10, FW_SEMIBOLD);

	g_ui.font_dpi = dpi;
}

// Get (and lazily create) the double buffer for the given client size.
static HDC _ui_backbuffer (
	_In_ INT w,
	_In_ INT h
)
{
	HDC hscreen;

	if (g_ui.mem_dc && g_ui.mem_w == w && g_ui.mem_h == h)
		return g_ui.mem_dc;

	if (g_ui.mem_dc)
	{
		SelectObject (g_ui.mem_dc, g_ui.mem_old_bmp);
		DeleteObject (g_ui.mem_bmp);
		DeleteDC (g_ui.mem_dc);

		g_ui.mem_dc = NULL;
		g_ui.mem_bmp = NULL;
		g_ui.mem_old_bmp = NULL;
	}

	hscreen = GetDC (NULL);

	if (!hscreen)
		return NULL;

	g_ui.mem_dc = CreateCompatibleDC (hscreen);
	g_ui.mem_bmp = CreateCompatibleBitmap (hscreen, w, h);

	ReleaseDC (NULL, hscreen);

	if (!g_ui.mem_dc || !g_ui.mem_bmp)
		return NULL;

	g_ui.mem_old_bmp = SelectObject (g_ui.mem_dc, g_ui.mem_bmp);
	g_ui.mem_w = w;
	g_ui.mem_h = h;

	return g_ui.mem_dc;
}

// Dispatch only paint / timer messages, so an in-place animation can run
// while a long synchronous cleanup operation is executing on the UI thread.
static VOID _ui_pump_paint (VOID)
{
	MSG msg;

	while (PeekMessageW (&msg, NULL, WM_PAINT, WM_PAINT, PM_REMOVE))
	{
		TranslateMessage (&msg);
		DispatchMessageW (&msg);
	}

	while (PeekMessageW (&msg, NULL, WM_ERASEBKGND, WM_ERASEBKGND, PM_REMOVE))
	{
		DispatchMessageW (&msg);
	}

	while (PeekMessageW (&msg, NULL, WM_TIMER, WM_TIMER, PM_REMOVE))
	{
		TranslateMessage (&msg);
		DispatchMessageW (&msg);
	}
}

// Invalidate just the clean button (the only part that animates).
static VOID _ui_invalidate_button (
	_In_ HWND hwnd_main
)
{
	if (!hwnd_main)
		return;

	if (IsRectEmpty (&g_ui.clean_btn_rect))
		InvalidateRect (hwnd_main, NULL, FALSE);
	else
		InvalidateRect (hwnd_main, &g_ui.clean_btn_rect, FALSE);
}

// Animate the progress & rocket towards target fraction with smooth momentum
// so consecutive stages feel continuously accelerating instead of stopping dead.
static VOID _ui_anim_to (
	_In_ HWND hwnd_main,
	_In_ FLOAT target,
	_In_ INT duration_ms
)
{
	ULONGLONG start;
	FLOAT from = g_ui.line_frac;
	FLOAT t, ease, vel;

	if (!hwnd_main || !IsWindowVisible (hwnd_main))
	{
		g_ui.line_frac = target;
		return;
	}

	if (target <= from || duration_ms <= 0)
	{
		g_ui.line_frac = target;
		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);

		return;
	}

	start = GetTickCount64 ();

	for (;;)
	{
		t = (FLOAT)(GetTickCount64 () - start) / (FLOAT)duration_ms;

		if (t > 1.0f)
			t = 1.0f;

		// smoothstep blended with slight forward acceleration bias
		ease = t * t * (3.0f - 2.0f * t);
		vel = 4.0f * t * (1.0f - t);	// peaks at 1.0 mid-stride

		g_ui.line_frac = from + (target - from) * ease;
		g_ui.rocket_boost = 0.35f + 0.50f * (g_ui.line_frac > 1.0f ? 1.0f : g_ui.line_frac) + 0.35f * vel;
		g_ui.anim_tick++;

		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);
		_ui_pump_paint ();

		if (t >= 1.0f)
			break;

		Sleep (UI_ANIM_FRAME_MS);
	}

	g_ui.line_frac = target;
}

// Final turbo boost: ignite full afterburner and accelerate exponentially
// (easeInCubic) off the right edge of the button before transitioning to green.
static VOID _ui_anim_launch (
	_In_ HWND hwnd_main
)
{
	ULONGLONG start;
	FLOAT from = g_ui.line_frac;
	FLOAT target = 1.26f;
	FLOAT t, ease;

	if (!hwnd_main || !IsWindowVisible (hwnd_main))
	{
		g_ui.line_frac = target;
		g_ui.rocket_launching = FALSE;
		return;
	}

	if (from < 0.85f)
		_ui_anim_to (hwnd_main, 0.92f, UI_ANIM_MS);

	from = g_ui.line_frac;
	g_ui.rocket_launching = TRUE;
	start = GetTickCount64 ();

	for (;;)
	{
		t = (FLOAT)(GetTickCount64 () - start) / (FLOAT)UI_ANIM_LAUNCH_MS;

		if (t > 1.0f)
			t = 1.0f;

		// exponential launch-off (t^2.5 approximated cleanly as t*t*(0.35 + 0.65*t))
		ease = t * t * (0.35f + 0.65f * t);

		g_ui.line_frac = from + (target - from) * ease;
		g_ui.rocket_boost = 0.90f + 1.05f * t;
		g_ui.anim_tick++;

		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);
		_ui_pump_paint ();

		if (t >= 1.0f)
			break;

		Sleep (UI_ANIM_FRAME_MS);
	}

	g_ui.line_frac = target;
	g_ui.rocket_launching = FALSE;
}

// Fade the clean button from "busy" into the "done" emerald color with a soft shimmer.
static VOID _ui_fade_done (
	_In_ HWND hwnd_main
)
{
	ULONGLONG start;

	if (!hwnd_main || !IsWindowVisible (hwnd_main))
	{
		g_ui.done_fade = 1.0f;
		return;
	}

	start = GetTickCount64 ();

	for (;;)
	{
		FLOAT t = (FLOAT)(GetTickCount64 () - start) / (FLOAT)UI_ANIM_FADE_MS;
		FLOAT inv;

		if (t > 1.0f)
			t = 1.0f;

		inv = 1.0f - t;
		g_ui.done_fade = 1.0f - inv * inv * inv;	// easeOutCubic

		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);
		_ui_pump_paint ();

		if (t >= 1.0f)
			break;

		Sleep (UI_ANIM_FRAME_MS);
	}

	g_ui.done_fade = 1.0f;
}

// ---------------------------------------------------------------------------
// Clean Status Feedback
// ---------------------------------------------------------------------------

VOID _ui_notify_cleaned (
	_In_ HWND hwnd_main,
	_In_ ULONG64 freed_bytes
)
{
	WCHAR size_buf[32];

	// final rocket afterburner sprint cleanly off the right edge before going green
	_ui_anim_launch (hwnd_main);

	g_ui.clean_state = UI_CLEAN_DONE;
	g_ui.done_fade = 0.0f;

	if (freed_bytes >= 1024ULL * 1024ULL)
	{
		_r_format_bytesize64 (size_buf, RTL_NUMBER_OF (size_buf), freed_bytes);
		_r_str_printf (g_ui.clean_status_text, RTL_NUMBER_OF (g_ui.clean_status_text), L"\u2713 \u5DF2\u91CA\u653E %s", size_buf);
	}
	else
	{
		_r_str_copy (g_ui.clean_status_text, RTL_NUMBER_OF (g_ui.clean_status_text), L"\u2713 \u6E05\u7406\u5B8C\u6210");
	}

	if (hwnd_main)
	{
		SetTimer (hwnd_main, UI_STATUS_TIMER_ID, 3000, NULL);

		if (IsWindowVisible (hwnd_main))
		{
			InvalidateRect (hwnd_main, NULL, FALSE);
			UpdateWindow (hwnd_main);
		}
	}

	_ui_fade_done (hwnd_main);
}

VOID _ui_on_timer (
	_In_ HWND hwnd_main,
	_In_ UINT_PTR timer_id
)
{
	if (timer_id == UI_STATUS_TIMER_ID)
	{
		KillTimer (hwnd_main, UI_STATUS_TIMER_ID);
		g_ui.clean_state = UI_CLEAN_IDLE;
		g_ui.clean_status_text[0] = UNICODE_NULL;
		g_ui.clean_stage = 0;
		g_ui.clean_stage_total = 0;
		g_ui.line_frac = 0.0f;
		g_ui.done_fade = 0.0f;
		g_ui.rocket_boost = 0.0f;
		g_ui.rocket_launching = FALSE;

		if (IsWindowVisible (hwnd_main))
			_ui_invalidate_button (hwnd_main);
	}
}

// Count the stages the given mask will actually execute on this system.
VOID _ui_clean_begin (
	_In_opt_ HWND hwnd_main,
	_In_ ULONG mask
)
{
	ULONG total = 0;
	INT i;

	for (i = 0; i < UI_REGION_COUNT; i++)
	{
		if ((mask & g_regions[i].mask) == g_regions[i].mask && _ui_region_is_enabled (i))
			total++;
	}

	g_ui.clean_stage = 0;
	g_ui.clean_stage_total = total;
	g_ui.line_frac = 0.04f;
	g_ui.done_fade = 1.0f;
	g_ui.rocket_boost = 0.40f;
	g_ui.rocket_launching = FALSE;
	g_ui.anim_tick = 0;

	if (hwnd_main && IsWindowVisible (hwnd_main))
	{
		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);
	}
}

// Advance the rocket & progress rail by one finished cleanup stage.
// Cap stage progress at 0.92f so the final turbo sprint in _ui_notify_cleaned
// always has dramatic runway to accelerate past 1.0f.
VOID _ui_clean_stage (
	_In_opt_ HWND hwnd_main
)
{
	if (g_ui.clean_stage < g_ui.clean_stage_total)
		g_ui.clean_stage++;

	if (g_ui.clean_stage_total > 0)
	{
		FLOAT stage_target = 0.04f + 0.88f * ((FLOAT)g_ui.clean_stage / (FLOAT)g_ui.clean_stage_total);

		_ui_anim_to (hwnd_main, stage_target, UI_ANIM_MS);
	}
	else if (hwnd_main && IsWindowVisible (hwnd_main))
	{
		_ui_invalidate_button (hwnd_main);
		UpdateWindow (hwnd_main);
	}
}

// ---------------------------------------------------------------------------
// Main Window Modern UI (3 Circular Ring Cards + Cleanup Regions + Status Button)
// ---------------------------------------------------------------------------

VOID _ui_main_layout (
	_In_ HWND hwnd_main
)
{
	HWND hlv = GetDlgItem (hwnd_main, IDC_LISTVIEW);
	HWND hbtn = GetDlgItem (hwnd_main, IDC_CLEAN);

	if (hlv)
		ShowWindow (hlv, SW_HIDE);

	if (hbtn)
		ShowWindow (hbtn, SW_HIDE);
}

VOID _ui_main_paint (
	_In_ HWND hwnd_main,
	_In_ HDC hdc_out,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
)
{
	RECT rc;
	HDC hdc;
	GpGraphics* gp = NULL;
	LONG dpi;
	BOOLEAN is_dark;
	COLORREF clr_bg, clr_card, clr_border, clr_hint, clr_text, clr_muted, clr_track;
	COLORREF clr_btn, clr_accent, clr_cb_bg, clr_hover;
	HFONT f_card_title, f_pct, f_sub, f_sec, f_hint, f_cb, f_btn;
	INT w, h, pad, gap, card_w, card_h, reg_top, reg_h, btn_h, i;
	ULONG mask;
	LPCWSTR btn_label;
	WCHAR buf[64], s_used[32], s_free[32], s_total[32];

	GetClientRect (hwnd_main, &rc);
	w = rc.right - rc.left;
	h = rc.bottom - rc.top;

	if (w <= 0 || h <= 0)
		return;

	g_ui.warn_level = warn_level;
	g_ui.danger_level = danger_level;

	dpi = _r_dc_getwindowdpi (hwnd_main);
	is_dark = _r_theme_isenabled ();

	clr_bg     = is_dark ? RGB (0x18, 0x1A, 0x20) : RGB (0xF5, 0xF7, 0xFA);
	clr_card   = is_dark ? RGB (0x20, 0x23, 0x2B) : RGB (0xFF, 0xFF, 0xFF);
	clr_border = is_dark ? RGB (0x32, 0x37, 0x44) : RGB (0xDC, 0xE2, 0xEC);
	clr_hint   = is_dark ? RGB (0x26, 0x2A, 0x35) : RGB (0xEE, 0xF2, 0xF7);
	clr_text   = is_dark ? RGB (0xF1, 0xF5, 0xF9) : RGB (0x0F, 0x17, 0x2A);
	clr_muted  = is_dark ? RGB (0x94, 0xA3, 0xB8) : RGB (0x64, 0x74, 0x8B);
	clr_track  = is_dark ? RGB (0x2F, 0x34, 0x41) : RGB (0xE2, 0xE8, 0xF0);
	clr_accent = is_dark ? RGB (0x3B, 0x82, 0xF6) : RGB (0x11, 0x18, 0x27);
	clr_cb_bg  = is_dark ? RGB (0x18, 0x1B, 0x22) : RGB (0xFF, 0xFF, 0xFF);
	clr_hover  = is_dark ? RGB (0x29, 0x2E, 0x3B) : RGB (0xF1, 0xF5, 0xF9);

	if (g_ui.clean_state == UI_CLEAN_DONE)
	{
		// fade from the charged electric blue into the emerald completion color
		clr_btn = _ui_blend (
			RGB (0x05, 0x96, 0x69),
			is_dark ? RGB (0x25, 0x63, 0xEB) : RGB (0x1D, 0x4E, 0xD8),
			g_ui.done_fade
		);

		btn_label = g_ui.clean_status_text;
	}
	else if (g_ui.clean_state == UI_CLEAN_BUSY)
	{
		clr_btn = is_dark ? RGB (0x16, 0x25, 0x5A) : RGB (0x1E, 0x29, 0x3B);
		btn_label = L"\u6B63\u5728\u6E05\u7406...";
	}
	else
	{
		// idle: the fill follows the memory pressure like the tray icon does,
		// so a nearly full machine is visible right on the button
		COLORREF clr_base;
		ULONG mem_pct = g_ui.mem_info.physical_memory.percent;

		if (mem_pct >= danger_level)
			clr_base = RGB (0xDC, 0x26, 0x26);
		else if (mem_pct >= warn_level)
			clr_base = RGB (0xEA, 0x58, 0x0C);
		else
			clr_base = is_dark ? RGB (0x25, 0x63, 0xEB) : RGB (0x11, 0x18, 0x27);

		clr_btn = g_ui.hover_clean_btn ? _ui_blend (RGB (0xFF, 0xFF, 0xFF), clr_base, 0.12f) : clr_base;
		btn_label = L"\u4E00\u952E\u6E05\u7406\u5185\u5B58";
	}

	hdc = _ui_backbuffer (w, h);

	if (!hdc)
		hdc = hdc_out;	// tight memory: draw straight to the window, no double buffering

	_r_dc_fillrect (hdc, &rc, clr_bg);

	if (g_ui.gp.ready && g_ui.gp.fn_CreateFromHDC (hdc, &gp) == GP_OK && gp)
		g_ui.gp.fn_SetSmoothingMode (gp, GP_SMOOTHING_ANTIALIAS);

	_ui_fonts_update (dpi);

	f_card_title = g_ui.f_card_title;
	f_pct        = g_ui.f_pct;
	f_sub        = g_ui.f_sub;
	f_sec        = g_ui.f_sec;
	f_hint       = g_ui.f_hint;
	f_cb         = g_ui.f_cb;
	f_btn        = g_ui.f_btn;

	pad = _r_dc_getdpi (12, dpi);
	gap = _r_dc_getdpi (10, dpi);
	btn_h = _r_dc_getdpi (36, dpi);
	card_w = (w - pad * 2 - gap * 2) / 3;
	card_h = _r_dc_getdpi (148, dpi);

	// 1. Top Row: 3 Circular Progress Ring Cards
	for (i = 0; i < 3; i++)
	{
		INT cx_left = pad + i * (card_w + gap);
		INT cy_top = pad;
		ULONG pct;
		COLORREF ring_clr;
		WCHAR title_s[64], sub_s[64];
		FLOAT r_cx, r_cy, rad, sw;
		RECT r_title, r_pct, r_sub;

		if (gp)
		{
			_ui_gp_round_rect (
				gp,
				(FLOAT)cx_left,
				(FLOAT)cy_top,
				(FLOAT)card_w,
				(FLOAT)card_h,
				(FLOAT)_r_dc_getdpi (10, dpi),
				_ui_argb (255, clr_card),
				_ui_argb (255, clr_border),
				1.0f
			);
		}

		if (i == 0)
		{
			pct = g_ui.mem_info.physical_memory.percent;
			ring_clr = _ui_ram_color (pct, warn_level, danger_level);
			_ui_format_gb (s_total, RTL_NUMBER_OF (s_total), g_ui.mem_info.physical_memory.total_bytes);
			_ui_format_gb (s_used, RTL_NUMBER_OF (s_used), g_ui.mem_info.physical_memory.used_bytes);
			_ui_format_gb (s_free, RTL_NUMBER_OF (s_free), g_ui.mem_info.physical_memory.free_bytes);
			_r_str_printf (title_s, RTL_NUMBER_OF (title_s), L"\u7269\u7406\u5185\u5B58 (%s)", s_total);
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"\u5DF2\u7528 %s \u00B7 \u53EF\u7528 %s", s_used, s_free);
		}
		else if (i == 1)
		{
			pct = g_ui.mem_info.page_file.percent;
			ring_clr = _ui_vmem_color (pct, warn_level, danger_level);
			_ui_format_gb (s_total, RTL_NUMBER_OF (s_total), g_ui.mem_info.page_file.total_bytes);
			_ui_format_gb (s_used, RTL_NUMBER_OF (s_used), g_ui.mem_info.page_file.used_bytes);
			_ui_format_gb (s_free, RTL_NUMBER_OF (s_free), g_ui.mem_info.page_file.free_bytes);
			_r_str_printf (title_s, RTL_NUMBER_OF (title_s), L"\u865A\u62DF\u5185\u5B58 (%s)", s_total);
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"\u5DF2\u7528 %s \u00B7 \u53EF\u7528 %s", s_used, s_free);
		}
		else
		{
			ULONG idle_pct = 100 - (g_ui.cpu_percent > 100 ? 100 : g_ui.cpu_percent);
			pct = g_ui.cpu_percent;
			ring_clr = _ui_cpu_color (pct);
			_r_str_copy (title_s, RTL_NUMBER_OF (title_s), L"\u5904\u7406\u5668 CPU");
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"\u8D1F\u8F7D %lu%% \u00B7 \u7A7A\u95F2 %lu%%", pct, idle_pct);
		}

		SetRect (&r_title, cx_left + _r_dc_getdpi (6, dpi), cy_top + _r_dc_getdpi (9, dpi), cx_left + card_w - _r_dc_getdpi (6, dpi), cy_top + _r_dc_getdpi (28, dpi));
		_ui_draw_text (hdc, f_card_title, clr_text, title_s, &r_title, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

		r_cx = (FLOAT)(cx_left + card_w / 2);
		r_cy = (FLOAT)(cy_top + _r_dc_getdpi (76, dpi));
		rad  = (FLOAT)_r_dc_getdpi (35, dpi);
		sw   = (FLOAT)_r_dc_getdpi (6, dpi);

		if (gp)
			_ui_gp_ring (gp, r_cx, r_cy, rad, sw, pct, _ui_argb (255, clr_track), _ui_argb (255, ring_clr));

		_r_str_printf (buf, RTL_NUMBER_OF (buf), L"%lu%%", pct);
		SetRect (&r_pct, cx_left, (INT)(r_cy - _r_dc_getdpi (14, dpi)), cx_left + card_w, (INT)(r_cy + _r_dc_getdpi (14, dpi)));
		_ui_draw_text (hdc, f_pct, clr_text, buf, &r_pct, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		SetRect (&r_sub, cx_left + _r_dc_getdpi (4, dpi), cy_top + card_h - _r_dc_getdpi (25, dpi), cx_left + card_w - _r_dc_getdpi (4, dpi), cy_top + card_h - _r_dc_getdpi (7, dpi));
		_ui_draw_text (hdc, f_sub, clr_muted, sub_s, &r_sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	}

	// 2. Middle Card: Cleanup Regions (4 rows, fits cleanly inside card with generous margin)
	reg_top = pad + card_h + gap;
	reg_h = h - reg_top - btn_h - gap - pad;

	if (gp)
	{
		_ui_gp_round_rect (
			gp,
			(FLOAT)pad,
			(FLOAT)reg_top,
			(FLOAT)(w - pad * 2),
			(FLOAT)reg_h,
			(FLOAT)_r_dc_getdpi (10, dpi),
			_ui_argb (255, clr_card),
			_ui_argb (255, clr_border),
			1.0f
		);
	}

	{
		INT in_pad = _r_dc_getdpi (12, dpi);
		INT hdr_h = _r_dc_getdpi (20, dpi);
		INT hint_y = reg_top + in_pad + hdr_h + _r_dc_getdpi (4, dpi);
		INT hint_h = _r_dc_getdpi (24, dpi);
		INT grid_y = hint_y + hint_h + _r_dc_getdpi (8, dpi);
		INT grid_avail_h = (reg_top + reg_h - _r_dc_getdpi (10, dpi)) - grid_y;
		INT grid_w = w - (pad + in_pad) * 2;
		INT col_w = grid_w / 2;
		INT row_h = UI_MAX (_r_dc_getdpi (20, dpi), grid_avail_h / 4);
		RECT r_sec, r_hint;

		SetRect (&r_sec, pad + in_pad, reg_top + in_pad - _r_dc_getdpi (2, dpi), w - pad - in_pad, reg_top + in_pad + hdr_h);
		_ui_draw_text (hdc, f_sec, clr_text, L"\u6E05\u7406\u533A\u57DF", &r_sec, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

		_r_str_printf (buf, RTL_NUMBER_OF (buf), L"\u7CFB\u7EDF\u5DE5\u4F5C\u96C6\uFF1A%lu%%", g_ui.mem_info.system_cache.percent);
		_ui_draw_text (hdc, f_sub, clr_muted, buf, &r_sec, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

		SetRect (&r_hint, pad + in_pad, hint_y, w - pad - in_pad, hint_y + hint_h);

		if (gp)
		{
			_ui_gp_round_rect (
				gp,
				(FLOAT)r_hint.left,
				(FLOAT)r_hint.top,
				(FLOAT)(r_hint.right - r_hint.left),
				(FLOAT)(r_hint.bottom - r_hint.top),
				(FLOAT)_r_dc_getdpi (5, dpi),
				_ui_argb (255, clr_hint),
				0,
				0.0f
			);
		}

		r_hint.left += _r_dc_getdpi (8, dpi);
		r_hint.right -= _r_dc_getdpi (6, dpi);
		_ui_draw_text (
			hdc,
			f_hint,
			clr_muted,
			L"\u63D0\u793A\uFF1A\u300C\u5907\u7528\u5217\u8868*\u300D\u4E0E\u300C\u5907\u7528\u5217\u8868(\u65E0\u4F18\u5148\u7EA7)\u300D\u4E92\u65A5\u4E8C\u9009\u4E00\uFF0C\u5E26 * \u9879\u53EF\u80FD\u77ED\u6682\u5361\u987F",
			&r_hint,
			DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
		);

		mask = _r_config_getulong (L"ReductMask2", REDUCT_MASK_DEFAULT);

		for (i = 0; i < UI_REGION_COUNT; i++)
		{
			INT row = i / 2;
			INT col = i % 2;
			INT x = pad + in_pad + col * col_w;
			INT y = grid_y + row * row_h;
			INT box_sz = _r_dc_getdpi (15, dpi);
			INT box_x = x + _r_dc_getdpi (4, dpi);
			INT box_y = y + (row_h - box_sz) / 2;
			BOOLEAN checked = (mask & g_regions[i].mask) == g_regions[i].mask;
			BOOLEAN enabled = _ui_region_is_enabled (i);
			RECT r_item, r_txt;

			SetRect (&r_item, x, y, x + col_w - _r_dc_getdpi (6, dpi), y + row_h);
			g_ui.region_rects[i] = r_item;

			if (g_ui.hover_region == i && enabled && gp)
			{
				_ui_gp_round_rect (
					gp,
					(FLOAT)r_item.left,
					(FLOAT)(r_item.top + 1),
					(FLOAT)(r_item.right - r_item.left),
					(FLOAT)(r_item.bottom - r_item.top - 2),
					(FLOAT)_r_dc_getdpi (5, dpi),
					_ui_argb (255, clr_hover),
					0,
					0.0f
				);
			}

			if (gp)
			{
				GpARGB fill_c = checked ? _ui_argb (enabled ? 255 : 110, clr_accent) : _ui_argb (255, clr_cb_bg);
				GpARGB brd_c = checked ? _ui_argb (enabled ? 255 : 110, clr_accent) : _ui_argb (enabled ? 255 : 110, clr_border);

				_ui_gp_round_rect (gp, (FLOAT)box_x, (FLOAT)box_y, (FLOAT)box_sz, (FLOAT)box_sz, (FLOAT)_r_dc_getdpi (3, dpi), fill_c, brd_c, 1.2f);

				if (checked && g_ui.gp.fn_DrawLine)
				{
					GpPen* pen_chk = NULL;

					if (g_ui.gp.fn_CreatePen1 (_ui_argb (255, RGB (0xFF, 0xFF, 0xFF)), (FLOAT)_r_dc_getdpi (2, dpi), GP_UNIT_PIXEL, &pen_chk) == GP_OK && pen_chk)
					{
						FLOAT x1 = (FLOAT)box_x + (FLOAT)box_sz * 0.24f;
						FLOAT y1 = (FLOAT)box_y + (FLOAT)box_sz * 0.52f;
						FLOAT x2 = (FLOAT)box_x + (FLOAT)box_sz * 0.44f;
						FLOAT y2 = (FLOAT)box_y + (FLOAT)box_sz * 0.72f;
						FLOAT x3 = (FLOAT)box_x + (FLOAT)box_sz * 0.78f;
						FLOAT y3 = (FLOAT)box_y + (FLOAT)box_sz * 0.30f;

						if (g_ui.gp.fn_SetPenStartCap)
							g_ui.gp.fn_SetPenStartCap (pen_chk, GP_LINECAP_ROUND);

						if (g_ui.gp.fn_SetPenEndCap)
							g_ui.gp.fn_SetPenEndCap (pen_chk, GP_LINECAP_ROUND);

						g_ui.gp.fn_DrawLine (gp, pen_chk, x1, y1, x2, y2);
						g_ui.gp.fn_DrawLine (gp, pen_chk, x2, y2, x3, y3);
						g_ui.gp.fn_DeletePen (pen_chk);
					}
				}
			}

			SetRect (&r_txt, box_x + box_sz + _r_dc_getdpi (8, dpi), y, r_item.right - _r_dc_getdpi (4, dpi), y + row_h);
			_ui_draw_text (hdc, f_cb, enabled ? clr_text : clr_muted, g_regions[i].label, &r_txt, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
		}
	}

	// 3. Bottom Primary Action + Square Settings Button
	SetRect (&g_ui.gear_rect, w - pad - btn_h, h - pad - btn_h, w - pad, h - pad);
	SetRect (&g_ui.clean_btn_rect, pad, h - pad - btn_h, w - pad - btn_h - gap, h - pad);

	if (gp)
	{
		FLOAT bx = (FLOAT)g_ui.clean_btn_rect.left;
		FLOAT by = (FLOAT)g_ui.clean_btn_rect.top;
		FLOAT bw = (FLOAT)(g_ui.clean_btn_rect.right - g_ui.clean_btn_rect.left);
		FLOAT bh = (FLOAT)(g_ui.clean_btn_rect.bottom - g_ui.clean_btn_rect.top);
		FLOAT br = (FLOAT)_r_dc_getdpi (8, dpi);

		_ui_gp_round_rect (
			gp,
			bx,
			by,
			bw,
			bh,
			br,
			_ui_argb (255, clr_btn),
			0,
			0.0f
		);

		// subtle emerald completion shimmer sweep as the button transitions to done
		if (g_ui.clean_state == UI_CLEAN_DONE && g_ui.done_fade > 0.02f && g_ui.done_fade < 0.98f)
		{
			if (_ui_gp_clip_round_rect (gp, bx, by, bw, bh, br))
			{
				FLOAT sw_w = (FLOAT)_r_dc_getdpi (54, dpi);
				FLOAT sw_x = bx - sw_w + (bw + sw_w * 2.0f) * g_ui.done_fade;
				FLOAT px[4], py[4];
				FLOAT slant = (FLOAT)_r_dc_getdpi (14, dpi);

				px[0] = sw_x + slant;        py[0] = by;
				px[1] = sw_x + sw_w + slant; py[1] = by;
				px[2] = sw_x + sw_w;         py[2] = by + bh;
				px[3] = sw_x;                py[3] = by + bh;
				_ui_gp_poly (gp, bx, by, 1.0f, 0.0f, px, py, 4, _ui_argb (48, RGB (0xFF, 0xFF, 0xFF)), 0, 0.0f);

				g_ui.gp.fn_ResetClip (gp);
			}
		}
	}

	if (g_ui.clean_state == UI_CLEAN_BUSY)
	{
		FLOAT bx = (FLOAT)g_ui.clean_btn_rect.left;
		FLOAT by = (FLOAT)g_ui.clean_btn_rect.top;
		FLOAT bw = (FLOAT)(g_ui.clean_btn_rect.right - g_ui.clean_btn_rect.left);
		FLOAT bh = (FLOAT)(g_ui.clean_btn_rect.bottom - g_ui.clean_btn_rect.top);
		FLOAT br = (FLOAT)_r_dc_getdpi (8, dpi);
		INT line_inset = _r_dc_getdpi (12, dpi);
		FLOAT line_h = (FLOAT)_r_dc_getdpi (28, dpi) * 0.1f;
		FLOAT line_x0 = bx + (FLOAT)line_inset;
		FLOAT line_x1 = bx + bw - (FLOAT)line_inset;
		FLOAT rail_cy = by + bh - (FLOAT)_r_dc_getdpi (85, dpi) * 0.1f;
		FLOAT line_y = rail_cy - line_h * 0.5f;
		FLOAT track_w = line_x1 - line_x0;
		FLOAT clamped_frac = g_ui.line_frac < 0.0f ? 0.0f : (g_ui.line_frac > 1.0f ? 1.0f : g_ui.line_frac);
		FLOAT nose_x = line_x0 + track_w * g_ui.line_frac;
		FLOAT sweep_w = (nose_x - bx) - (FLOAT)_r_dc_getdpi (4, dpi);
		COLORREF clr_sweep = is_dark ? RGB (0x25, 0x63, 0xEB) : RGB (0x1D, 0x4E, 0xD8);
		RECT r_txt = g_ui.clean_btn_rect;

		// keep the caption cleanly separated above the horizontal rocket lane
		r_txt.top += _r_dc_getdpi (1, dpi);
		r_txt.bottom = (LONG)(rail_cy - (FLOAT)_r_dc_getdpi (5, dpi));

		if (gp && track_w > 4.0f)
		{
			BOOLEAN clipped = _ui_gp_clip_round_rect (gp, bx, by, bw, bh, br);

			// 1. full-height luminous electric-blue sweep fill behind the rocket
			if (sweep_w > 1.0f)
			{
				FLOAT sw_draw = sweep_w > bw ? bw : sweep_w;
				FLOAT glow_x = bx + sw_draw;
				FLOAT g1 = (FLOAT)_r_dc_getdpi (64, dpi);
				FLOAT g2 = (FLOAT)_r_dc_getdpi (34, dpi);
				FLOAT g3 = (FLOAT)_r_dc_getdpi (14, dpi);

				_ui_gp_round_rect (gp, bx, by, sw_draw, bh, 0.0f, _ui_argb (230, clr_sweep), 0, 0.0f);

				// soft layered cyan wake right behind the rocket head
				if (glow_x > bx)
				{
					_ui_gp_round_rect (gp, glow_x - g1, by, g1, bh, 0.0f, _ui_argb (24, RGB (0x38, 0xBD, 0xF8)), 0, 0.0f);
					_ui_gp_round_rect (gp, glow_x - g2, by, g2, bh, 0.0f, _ui_argb (40, RGB (0x38, 0xBD, 0xF8)), 0, 0.0f);
					_ui_gp_round_rect (gp, glow_x - g3, by, g3, bh, 0.0f, _ui_argb (58, RGB (0x7D, 0xD3, 0xFC)), 0, 0.0f);
				}
			}

			// 2. horizontal aerodynamic speed streaks streaming leftward
			{
				static const FLOAT streak_y_frac[4] = { 0.22f, 0.42f, 0.62f, 0.80f };
				static const INT streak_len_dp[4] = { 26, 18, 34, 22 };
				static const INT streak_spd_dp[4] = { 7, 10, 8, 12 };
				INT s;
				FLOAT boost_mul = g_ui.rocket_launching ? 1.85f : (0.85f + g_ui.rocket_boost * 0.55f);

				for (s = 0; s < 4; s++)
				{
					FLOAT slen = (FLOAT)_r_dc_getdpi (streak_len_dp[s], dpi) * (g_ui.rocket_launching ? 1.45f : 1.0f);
					FLOAT span = bw + slen;
					FLOAT step = (FLOAT)_r_dc_getdpi (streak_spd_dp[s], dpi) * boost_mul;
					FLOAT offset = (FLOAT)((ULONG)(g_ui.anim_tick * (ULONG)(step > 1.0f ? step : 1.0f) + (ULONG)(s * 97)) % (ULONG)(span > 1.0f ? span : 1.0f));
					FLOAT sx = bx + bw - offset;
					FLOAT sy = by + bh * streak_y_frac[s];
					FLOAT sh = (FLOAT)_r_dc_getdpi (12, dpi) * 0.1f;
					BYTE alpha = (BYTE)(g_ui.rocket_launching ? (64 + (s % 2) * 32) : (34 + (s % 2) * 20));

					_ui_gp_round_rect (gp, sx, sy, slen, sh, sh * 0.5f, _ui_argb (alpha, RGB (0xE0, 0xF2, 0xFE)), 0, 0.0f);
				}
			}

			// 3. bottom plasma track rail + glowing exhaust wake
			_ui_gp_round_rect (
				gp,
				line_x0,
				line_y,
				track_w,
				line_h,
				line_h * 0.5f,
				_ui_argb (46, RGB (0xFF, 0xFF, 0xFF)),
				0,
				0.0f
			);

			{
				FLOAT rail_end = nose_x - (FLOAT)_r_dc_getdpi (14, dpi);
				FLOAT fill_w = rail_end - line_x0;

				if (g_ui.rocket_launching)
					fill_w = track_w * clamped_frac;

				if (fill_w > track_w)
					fill_w = track_w;

				if (fill_w > line_h)
				{
					FLOAT bloom_h = line_h + (FLOAT)_r_dc_getdpi (3, dpi);

					// soft cyan plasma bloom
					_ui_gp_round_rect (
						gp,
						line_x0,
						rail_cy - bloom_h * 0.5f,
						fill_w,
						bloom_h,
						bloom_h * 0.5f,
						_ui_argb (g_ui.rocket_launching ? 120 : 82, RGB (0x38, 0xBD, 0xF8)),
						0,
						0.0f
					);

					// crisp white-cyan core rail
					_ui_gp_round_rect (
						gp,
						line_x0,
						line_y,
						fill_w,
						line_h,
						line_h * 0.5f,
						_ui_argb (242, RGB (0xE0, 0xF2, 0xFE)),
						0,
						0.0f
					);
				}
			}

			// 4. sleek horizontal aerodynamic rocket at the head of the plasma trail
			if (g_ui.clean_stage_total > 0)
			{
				_ui_gp_rocket (
					gp,
					nose_x + (FLOAT)_r_dc_getdpi (6, dpi),
					rail_cy,
					dpi,
					g_ui.anim_tick,
					g_ui.rocket_boost,
					g_ui.rocket_launching,
					_ui_argb (220, RGB (0x17, 0x25, 0x54))
				);
			}

			if (clipped)
				g_ui.gp.fn_ResetClip (gp);
		}

		// caption and stage counter sit cleanly in the upper band above the rocket
		_ui_draw_text (hdc, f_btn, RGB (0xFF, 0xFF, 0xFF), btn_label, &r_txt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		if (g_ui.clean_stage_total > 0)
		{
			WCHAR stg[24];
			RECT r_stg = r_txt;

			r_stg.left = r_stg.right - _r_dc_getdpi (64, dpi);
			r_stg.right -= _r_dc_getdpi (14, dpi);

			_r_str_printf (stg, RTL_NUMBER_OF (stg), L"%lu/%lu", g_ui.clean_stage, g_ui.clean_stage_total);
			_ui_draw_text (hdc, f_sub, RGB (0xE0, 0xF2, 0xFE), stg, &r_stg, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
		}
	}
	else
	{
		_ui_draw_text (hdc, f_btn, RGB (0xFF, 0xFF, 0xFF), btn_label, &g_ui.clean_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}

	// focus ring for keyboard users, only while the action is available
	if (gp && g_ui.has_focus && g_ui.clean_state == UI_CLEAN_IDLE)
	{
		FLOAT ring_off = (FLOAT)_r_dc_getdpi (3, dpi);
		FLOAT ring_w = (FLOAT)_r_dc_getdpi (2, dpi);

		_ui_gp_round_rect (
			gp,
			(FLOAT)g_ui.clean_btn_rect.left - ring_off,
			(FLOAT)g_ui.clean_btn_rect.top - ring_off,
			(FLOAT)(g_ui.clean_btn_rect.right - g_ui.clean_btn_rect.left) + ring_off * 2.0f,
			(FLOAT)(g_ui.clean_btn_rect.bottom - g_ui.clean_btn_rect.top) + ring_off * 2.0f,
			(FLOAT)_r_dc_getdpi (8, dpi) + ring_off,
			0,
			_ui_argb (255, clr_accent),
			ring_w
		);
	}

	// 4. Square settings button (gear), right of the primary action
	if (gp)
	{
		FLOAT gx = (FLOAT)((g_ui.gear_rect.left + g_ui.gear_rect.right) / 2);
		FLOAT gy = (FLOAT)((g_ui.gear_rect.top + g_ui.gear_rect.bottom) / 2);
		FLOAT gr = (FLOAT)_r_dc_getdpi (6, dpi);
		FLOAT gt = (FLOAT)_r_dc_getdpi (3, dpi);
		COLORREF clr_gear = g_ui.hover_gear ? clr_text : clr_muted;
		GpPen* pen_gear = NULL;
		FLOAT dir[8][2] = {
			{ 0.0f, -1.0f }, { 0.7071f, -0.7071f }, { 1.0f, 0.0f }, { 0.7071f, 0.7071f },
			{ 0.0f, 1.0f }, { -0.7071f, 0.7071f }, { -1.0f, 0.0f }, { -0.7071f, -0.7071f }
		};
		INT k;

		_ui_gp_round_rect (
			gp,
			(FLOAT)g_ui.gear_rect.left,
			(FLOAT)g_ui.gear_rect.top,
			(FLOAT)(g_ui.gear_rect.right - g_ui.gear_rect.left),
			(FLOAT)(g_ui.gear_rect.bottom - g_ui.gear_rect.top),
			(FLOAT)_r_dc_getdpi (8, dpi),
			_ui_argb (255, g_ui.hover_gear ? clr_hover : clr_card),
			_ui_argb (255, clr_border),
			1.0f
		);

		if (g_ui.gp.fn_CreatePen1 (_ui_argb (255, clr_gear), (FLOAT)_r_dc_getdpi (2, dpi), GP_UNIT_PIXEL, &pen_gear) == GP_OK && pen_gear)
		{
			g_ui.gp.fn_DrawEllipse (gp, pen_gear, gx - gr, gy - gr, gr * 2.0f, gr * 2.0f);

			for (k = 0; k < 8; k++)
			{
				g_ui.gp.fn_DrawLine (
					gp,
					pen_gear,
					gx + dir[k][0] * (gr - 1.0f), gy + dir[k][1] * (gr - 1.0f),
					gx + dir[k][0] * (gr + gt), gy + dir[k][1] * (gr + gt)
				);
			}

			g_ui.gp.fn_DeletePen (pen_gear);
		}
	}

	if (gp)
		g_ui.gp.fn_DeleteGraphics (gp);

	if (hdc != hdc_out)
		BitBlt (hdc_out, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
}

VOID _ui_main_mousemove (
	_In_ HWND hwnd_main,
	_In_ INT x,
	_In_ INT y
)
{
	POINT pt = { x, y };
	INT new_reg = -1;
	BOOLEAN new_btn;
	BOOLEAN new_gear;
	INT i;

	if (!g_ui.tracking_mouse)
	{
		TRACKMOUSEEVENT tme = {0};

		tme.cbSize = sizeof (tme);
		tme.dwFlags = TME_LEAVE;
		tme.hwndTrack = hwnd_main;
		TrackMouseEvent (&tme);
		g_ui.tracking_mouse = TRUE;
	}

	for (i = 0; i < UI_REGION_COUNT; i++)
	{
		if (PtInRect (&g_ui.region_rects[i], pt))
		{
			new_reg = i;
			break;
		}
	}

	new_btn = PtInRect (&g_ui.clean_btn_rect, pt) ? TRUE : FALSE;
	new_gear = PtInRect (&g_ui.gear_rect, pt) ? TRUE : FALSE;

	if (new_reg != g_ui.hover_region || new_btn != g_ui.hover_clean_btn || new_gear != g_ui.hover_gear)
	{
		g_ui.hover_region = new_reg;
		g_ui.hover_clean_btn = new_btn;
		g_ui.hover_gear = new_gear;
		InvalidateRect (hwnd_main, NULL, FALSE);
	}
}

VOID _ui_main_mouseleave (
	_In_ HWND hwnd_main
)
{
	g_ui.tracking_mouse = FALSE;

	if (g_ui.hover_region != -1 || g_ui.hover_clean_btn || g_ui.hover_gear)
	{
		g_ui.hover_region = -1;
		g_ui.hover_clean_btn = FALSE;
		g_ui.hover_gear = FALSE;
		InvalidateRect (hwnd_main, NULL, FALSE);
	}
}

BOOLEAN _ui_main_ishover (
	VOID
)
{
	return (g_ui.hover_clean_btn || g_ui.hover_gear || (g_ui.hover_region >= 0 && _ui_region_is_enabled (g_ui.hover_region)));
}

VOID _ui_main_focus (
	_In_ HWND hwnd_main,
	_In_ BOOLEAN is_focused
)
{
	if (g_ui.has_focus != is_focused)
	{
		g_ui.has_focus = is_focused;
		_ui_invalidate_button (hwnd_main);
	}
}

BOOLEAN _ui_trigger_clean (
	_In_ HWND hwnd_main
)
{
	if (g_ui.clean_state != UI_CLEAN_IDLE)
		return FALSE;

	KillTimer (hwnd_main, UI_STATUS_TIMER_ID);
	g_ui.clean_state = UI_CLEAN_BUSY;
	g_ui.line_frac = 0.0f;
	g_ui.done_fade = 1.0f;
	InvalidateRect (hwnd_main, &g_ui.clean_btn_rect, FALSE);
	UpdateWindow (hwnd_main);

	PostMessageW (hwnd_main, WM_COMMAND, MAKEWPARAM (IDC_CLEAN, BN_CLICKED), 0);

	return TRUE;
}

BOOLEAN _ui_main_lbuttondown (
	_In_ HWND hwnd_main,
	_In_ INT x,
	_In_ INT y
)
{
	POINT pt = { x, y };
	INT i;

	if (PtInRect (&g_ui.clean_btn_rect, pt))
		return _ui_trigger_clean (hwnd_main);

	if (PtInRect (&g_ui.gear_rect, pt))
	{
		PostMessageW (hwnd_main, WM_COMMAND, MAKEWPARAM (IDM_SETTINGS, 0), 0);
		return TRUE;
	}

	for (i = 0; i < UI_REGION_COUNT; i++)
	{
		if (PtInRect (&g_ui.region_rects[i], pt))
		{
			ULONG mask;
			BOOLEAN currently_on;

			if (!_ui_region_is_enabled (i))
				return TRUE;

			mask = _r_config_getulong (L"ReductMask2", REDUCT_MASK_DEFAULT);
			currently_on = (mask & g_regions[i].mask) == g_regions[i].mask;

			if (!currently_on && g_regions[i].requires_confirm)
			{
				if (!_r_show_confirmmessage (hwnd_main, _r_locale_getstring (IDS_QUESTION_WARNING), NULL, L"IsShowWarningConfirmation", FALSE))
					return TRUE;
			}

			if (currently_on)
			{
				mask &= ~g_regions[i].mask;
			}
			else
			{
				mask |= g_regions[i].mask;

				if (g_regions[i].mutex_mask)
					mask &= ~g_regions[i].mutex_mask;
			}

			_r_config_setulong (L"ReductMask2", mask);
			InvalidateRect (hwnd_main, NULL, FALSE);
			return TRUE;
		}
	}

	return FALSE;
}

// ---------------------------------------------------------------------------
// Full-Size Squircle Dual-Line Tray Icon (Larger & Higher Contrast)
// ---------------------------------------------------------------------------

static VOID _ui_draw_squircle_bg (
	_In_ HDC hdc,
	_In_ COLORREF bg_clr,
	_In_ COLORREF pen_clr,
	_In_ COLORREF brush_clr,
	_In_ LPCRECT rect,
	_In_ BOOLEAN is_round
)
{
	HGDIOBJ prev_brush, prev_pen;
	COLORREF prev_clr;
	INT w = rect->right - rect->left;
	INT r = UI_MAX (4, w / 4);

	prev_brush = SelectObject (hdc, GetStockObject (DC_BRUSH));
	prev_pen = SelectObject (hdc, GetStockObject (DC_PEN));
	prev_clr = SetBkColor (hdc, bg_clr);

	SetDCPenColor (hdc, pen_clr);
	SetDCBrushColor (hdc, brush_clr);

	_r_dc_fillrect (hdc, rect, bg_clr);

	if (is_round)
	{
		RoundRect (hdc, rect->left, rect->top, rect->right, rect->bottom, r, r);
	}
	else
	{
		Rectangle (hdc, rect->left, rect->top, rect->right, rect->bottom);
	}

	SelectObject (hdc, prev_brush);
	SelectObject (hdc, prev_pen);
	SetBkColor (hdc, prev_clr);
}

HICON _ui_iconcreate_dual (
	_In_ ULONG ram_percent,
	_In_ ULONG cpu_percent,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
)
{
	static HICON s_hicon = NULL;

	ICONINFO ii = {0};
	HICON hicon_new;
	HGDIOBJ prev_bmp, prev_font;
	HFONT hfont_top, hfont_bot;
	LOGFONTW lf = {0};
	COLORREF bg_color, ram_text_clr, cpu_text_clr;
	RECT rc_top, rc_bot;
	WCHAR txt_ram[8], txt_cpu[8];
	INT prev_mode, w, h, half_h;
	BOOLEAN is_border, is_round, is_transparent, has_danger;

	ram_text_clr = _r_config_getulong (L"TrayColorText", TRAY_COLOR_TEXT);
	bg_color = _r_config_getulong (L"TrayColorBg", TRAY_COLOR_BG);

	is_transparent = _r_config_getboolean (L"TrayUseTransparency", FALSE);
	is_border = _r_config_getboolean (L"TrayShowBorder", FALSE);
	is_round = _r_config_getboolean (L"TrayRoundCorners", TRUE);

	has_danger = (ram_percent >= danger_level);

	if (has_danger || ram_percent >= warn_level)
	{
		if (_r_config_getboolean (L"TrayChangeBg", TRUE))
		{
			bg_color = has_danger
				? _r_config_getulong (L"TrayColorDanger", TRAY_COLOR_DANGER)
				: _r_config_getulong (L"TrayColorWarning", TRAY_COLOR_WARNING);
			is_transparent = FALSE;
		}
		else
		{
			ram_text_clr = has_danger
				? _r_config_getulong (L"TrayColorDanger", TRAY_COLOR_DANGER)
				: _r_config_getulong (L"TrayColorWarning", TRAY_COLOR_WARNING);
		}
	}

	// High-contrast bright cyan/yellow/red for bottom CPU line so it pops on dark/green bg
	if (cpu_percent >= 85)
		cpu_text_clr = RGB (0xFF, 0xD1, 0xD1);
	else if (cpu_percent >= 65)
		cpu_text_clr = RGB (0xFD, 0xE6, 0x8A);
	else
		cpu_text_clr = RGB (0xBA, 0xE6, 0xFD);

	if (ram_percent > 99)
		ram_percent = 99;

	if (cpu_percent > 99)
		cpu_percent = 99;

	_r_str_fromulong (txt_ram, RTL_NUMBER_OF (txt_ram), ram_percent);
	_r_str_fromulong (txt_cpu, RTL_NUMBER_OF (txt_cpu), cpu_percent);

	w = config.icon_size.right;
	h = config.icon_size.bottom;
	half_h = h / 2;

	// Full-bleed rects with slight overlap into padding for maximum legibility
	// no separator line: at 16px it read as a fraction slash ("48/6")
	SetRect (&rc_top, 0, -1, w, half_h + 1);
	SetRect (&rc_bot, 0, half_h - 1, w, h + 1);

	lf.lfWeight = FW_BOLD;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = _r_config_getboolean (L"TrayUseAntialiasing", TRUE) ? CLEARTYPE_QUALITY : NONANTIALIASED_QUALITY;
	_r_str_copy (lf.lfFaceName, LF_FACESIZE, L"Segoe UI");

	lf.lfHeight = -UI_MAX (9, (INT)((FLOAT)h * 0.58f));
	hfont_top = CreateFontIndirectW (&lf);

	lf.lfHeight = -UI_MAX (9, (INT)((FLOAT)h * 0.50f));
	hfont_bot = CreateFontIndirectW (&lf);

	// Color DC
	prev_bmp = SelectObject (config.hdc, config.hbitmap);
	prev_mode = SetBkMode (config.hdc, TRANSPARENT);

	_ui_draw_squircle_bg (
		config.hdc,
		bg_color,
		is_border ? ram_text_clr : bg_color,
		is_transparent ? ram_text_clr : bg_color,
		&config.icon_size,
		is_round
	);

	prev_font = SelectObject (config.hdc, hfont_top);
	SetTextColor (config.hdc, ram_text_clr);
	DrawTextW (config.hdc, txt_ram, -1, &rc_top, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);

	SelectObject (config.hdc, hfont_bot);
	SetTextColor (config.hdc, cpu_text_clr);
	DrawTextW (config.hdc, txt_cpu, -1, &rc_bot, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);

	SelectObject (config.hdc, prev_font);
	SetBkMode (config.hdc, prev_mode);
	SelectObject (config.hdc, prev_bmp);

	// Mask DC
	prev_bmp = SelectObject (config.hdc_mask, config.hbitmap_mask);
	prev_mode = SetBkMode (config.hdc_mask, TRANSPARENT);

	_ui_draw_squircle_bg (
		config.hdc_mask,
		TRAY_COLOR_WHITE,
		is_border ? TRAY_COLOR_BLACK : TRAY_COLOR_WHITE,
		is_transparent ? TRAY_COLOR_WHITE : TRAY_COLOR_BLACK,
		&config.icon_size,
		is_round
	);

	prev_font = SelectObject (config.hdc_mask, hfont_top);
	SetTextColor (config.hdc_mask, TRAY_COLOR_BLACK);
	DrawTextW (config.hdc_mask, txt_ram, -1, &rc_top, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);

	SelectObject (config.hdc_mask, hfont_bot);
	SetTextColor (config.hdc_mask, TRAY_COLOR_BLACK);
	DrawTextW (config.hdc_mask, txt_cpu, -1, &rc_bot, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);

	SelectObject (config.hdc_mask, prev_font);
	SetBkMode (config.hdc_mask, prev_mode);
	SelectObject (config.hdc_mask, prev_bmp);

	DeleteObject (hfont_top);
	DeleteObject (hfont_bot);

	ii.hbmMask = config.hbitmap_mask;
	ii.hbmColor = config.hbitmap;
	ii.fIcon = TRUE;

	hicon_new = CreateIconIndirect (&ii);

	if (s_hicon)
		DestroyIcon (s_hicon);

	s_hicon = hicon_new;

	return s_hicon;
}

// ---------------------------------------------------------------------------
// Public Lifecycle & Metric Sync
// ---------------------------------------------------------------------------

VOID _ui_init (
	_In_ HWND hwnd_main
)
{
	g_ui.hwnd_main = hwnd_main;
	g_ui.hover_region = -1;
	g_ui.hover_clean_btn = FALSE;
	g_ui.clean_state = UI_CLEAN_IDLE;
	g_ui.clean_status_text[0] = UNICODE_NULL;
	g_ui.warn_level = DEFAULT_WARNING_LEVEL;
	g_ui.danger_level = DEFAULT_DANGER_LEVEL;

	_ui_gp_init ();
	_ui_update_cpu ();
	_ui_main_layout (hwnd_main);
}

VOID _ui_release_cache (
	VOID
)
{
	if (g_ui.mem_dc)
	{
		SelectObject (g_ui.mem_dc, g_ui.mem_old_bmp);
		DeleteObject (g_ui.mem_bmp);
		DeleteDC (g_ui.mem_dc);

		g_ui.mem_dc = NULL;
		g_ui.mem_bmp = NULL;
		g_ui.mem_old_bmp = NULL;
		g_ui.mem_w = 0;
		g_ui.mem_h = 0;
	}
}

// the dark theme of the routine library paints the window border with
// WND_BORDER_CLR (RGB (0x90, 0x10, 0x20), a dark red) through
// DwmSetWindowAttribute; override it with our own shade so the window edge
// matches the dark cards instead of glowing red
#define UI_DWMWA_BORDER_COLOR 34
#define UI_DWMWA_COLOR_DEFAULT 0xFFFFFFFFUL

typedef HRESULT (WINAPI *UI_PFN_DWM_SET_WINDOW_ATTRIBUTE) (HWND, DWORD, LPCVOID, DWORD);

static UI_PFN_DWM_SET_WINDOW_ATTRIBUTE _ui_get_dwm_setter (
	VOID
)
{
	static UI_PFN_DWM_SET_WINDOW_ATTRIBUTE pfn = NULL;
	static BOOLEAN is_loaded = FALSE;

	if (!is_loaded)
	{
		HMODULE hmod = LoadLibraryW (L"dwmapi.dll");

		if (hmod)
			pfn = (UI_PFN_DWM_SET_WINDOW_ATTRIBUTE) GetProcAddress (hmod, "DwmSetWindowAttribute");

		is_loaded = TRUE;
	}

	return pfn;
}

static VOID _ui_apply_window_border (
	_In_ HWND hwnd
)
{
	UI_PFN_DWM_SET_WINDOW_ATTRIBUTE pfn = _ui_get_dwm_setter ();
	COLORREF clr;

	if (!pfn || !IsWindow (hwnd))
		return;

	clr = _r_theme_isenabled () ? RGB (0x32, 0x37, 0x44) : UI_DWMWA_COLOR_DEFAULT;

	pfn (hwnd, UI_DWMWA_BORDER_COLOR, &clr, sizeof (clr));
}

static BOOL CALLBACK _ui_fix_borders_proc (
	_In_ HWND hwnd,
	_In_ LPARAM lparam
)
{
	ULONG pid = 0;

	(void) lparam;

	GetWindowThreadProcessId (hwnd, &pid);

	if (pid == GetCurrentProcessId () && IsWindowVisible (hwnd))
		_ui_apply_window_border (hwnd);

	return TRUE;
}

VOID _ui_fix_borders (
	VOID
)
{
	EnumWindows (&_ui_fix_borders_proc, 0);
}

VOID _ui_uninit (
	VOID
)
{
	_ui_release_cache ();

	DeleteObject (g_ui.f_card_title);
	DeleteObject (g_ui.f_pct);
	DeleteObject (g_ui.f_sub);
	DeleteObject (g_ui.f_sec);
	DeleteObject (g_ui.f_hint);
	DeleteObject (g_ui.f_cb);
	DeleteObject (g_ui.f_btn);

	g_ui.f_card_title = NULL;
	g_ui.f_pct = NULL;
	g_ui.f_sub = NULL;
	g_ui.f_sec = NULL;
	g_ui.f_hint = NULL;
	g_ui.f_cb = NULL;
	g_ui.f_btn = NULL;
	g_ui.font_dpi = 0;

	if (g_ui.gp.ready && g_ui.gp.fn_Shutdown)
	{
		g_ui.gp.fn_Shutdown (g_ui.gp.token);
		g_ui.gp.ready = FALSE;
	}

	if (g_ui.gp.hmod)
	{
		FreeLibrary (g_ui.gp.hmod);
		g_ui.gp.hmod = NULL;
	}
}

// Copy the latest metrics into the state; repaint only when something
// visible actually changed (the 1s timer would otherwise repaint forever).
VOID _ui_update_metrics (
	_In_ HWND hwnd_main,
	_In_ PR_MEMORY_INFO mem_info,
	_In_ ULONG cpu_percent
)
{
	BOOLEAN changed;

	changed = !g_ui.last_valid ||
		g_ui.last_cpu != cpu_percent ||
		g_ui.last_info.physical_memory.percent != mem_info->physical_memory.percent ||
		g_ui.last_info.physical_memory.used_bytes != mem_info->physical_memory.used_bytes ||
		g_ui.last_info.physical_memory.free_bytes != mem_info->physical_memory.free_bytes ||
		g_ui.last_info.physical_memory.total_bytes != mem_info->physical_memory.total_bytes ||
		g_ui.last_info.page_file.percent != mem_info->page_file.percent ||
		g_ui.last_info.page_file.used_bytes != mem_info->page_file.used_bytes ||
		g_ui.last_info.page_file.free_bytes != mem_info->page_file.free_bytes ||
		g_ui.last_info.page_file.total_bytes != mem_info->page_file.total_bytes ||
		g_ui.last_mask != _r_config_getulong (L"ReductMask2", REDUCT_MASK_DEFAULT);

	g_ui.mem_info = *mem_info;
	g_ui.cpu_percent = cpu_percent;
	g_ui.last_info = *mem_info;
	g_ui.last_cpu = cpu_percent;
	g_ui.last_mask = _r_config_getulong (L"ReductMask2", REDUCT_MASK_DEFAULT);
	g_ui.last_valid = TRUE;

	if (changed && hwnd_main && IsWindowVisible (hwnd_main))
		InvalidateRect (hwnd_main, NULL, FALSE);
}
