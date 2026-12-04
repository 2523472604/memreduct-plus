// Mem Reduct+ Modern UI & CPU Monitor Extension
// Pure Win32 + dynamic GDI+ Flat API (zero core memory-cleaning changes)

#include "ui_modern.h"
#include "rapp.h"

#include <shellapi.h>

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
typedef GpStatus (WINAPI *PFN_GdipDrawLine)(GpGraphics*, GpPen*, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipCreatePath)(INT, GpPath**);
typedef GpStatus (WINAPI *PFN_GdipDeletePath)(GpPath*);
typedef GpStatus (WINAPI *PFN_GdipAddPathArc)(GpPath*, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT, FLOAT);
typedef GpStatus (WINAPI *PFN_GdipClosePathFigure)(GpPath*);
typedef GpStatus (WINAPI *PFN_GdipFillPath)(GpGraphics*, PVOID, GpPath*);
typedef GpStatus (WINAPI *PFN_GdipDrawPath)(GpGraphics*, GpPen*, GpPath*);

typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);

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
	PFN_GdipDrawLine fn_DrawLine;
	PFN_GdipCreatePath fn_CreatePath;
	PFN_GdipDeletePath fn_DeletePath;
	PFN_GdipAddPathArc fn_AddPathArc;
	PFN_GdipClosePathFigure fn_ClosePathFigure;
	PFN_GdipFillPath fn_FillPath;
	PFN_GdipDrawPath fn_DrawPath;
} GP_API;

// ---------------------------------------------------------------------------
// Cleanup Region Descriptors (mapped 1:1 to Mem Reduct v3.5.1 ReductMask2)
// ---------------------------------------------------------------------------

#define UI_REGION_COUNT 7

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
// Module State
// ---------------------------------------------------------------------------

typedef struct _UI_STATE
{
	GP_API gp;
	HMODULE hdwm;
	PFN_DwmSetWindowAttribute fn_DwmSetWindowAttribute;

	HWND hwnd_main;
	HWND hwnd_flyout;
	BOOLEAN flyout_registered;
	BOOLEAN flyout_visible;
	BOOLEAN flyout_btn_hover;
	RECT flyout_btn_rect;
	RECT flyout_tray_rect;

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

	// Main window hit-test rectangles
	RECT region_rects[UI_REGION_COUNT];
	RECT clean_btn_rect;
	INT hover_region;
	BOOLEAN hover_clean_btn;
	BOOLEAN tracking_mouse;
} UI_STATE;

static UI_STATE g_ui = {0};

#define UI_FLYOUT_CLASS L"MemReductModernFlyout"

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
	g_ui.gp.fn_DrawLine = (PFN_GdipDrawLine)GetProcAddress (g_ui.gp.hmod, "GdipDrawLine");
	g_ui.gp.fn_CreatePath = (PFN_GdipCreatePath)GetProcAddress (g_ui.gp.hmod, "GdipCreatePath");
	g_ui.gp.fn_DeletePath = (PFN_GdipDeletePath)GetProcAddress (g_ui.gp.hmod, "GdipDeletePath");
	g_ui.gp.fn_AddPathArc = (PFN_GdipAddPathArc)GetProcAddress (g_ui.gp.hmod, "GdipAddPathArc");
	g_ui.gp.fn_ClosePathFigure = (PFN_GdipClosePathFigure)GetProcAddress (g_ui.gp.hmod, "GdipClosePathFigure");
	g_ui.gp.fn_FillPath = (PFN_GdipFillPath)GetProcAddress (g_ui.gp.hmod, "GdipFillPath");
	g_ui.gp.fn_DrawPath = (PFN_GdipDrawPath)GetProcAddress (g_ui.gp.hmod, "GdipDrawPath");

	if (!g_ui.gp.fn_Startup || !g_ui.gp.fn_CreateFromHDC || !g_ui.gp.fn_DrawArc || !g_ui.gp.fn_CreatePath)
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

	g_ui.gp.fn_AddPathArc (path, x, y, d, d, 180.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x + w - d, y, d, d, 270.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x + w - d, y + h - d, d, d, 0.0f, 90.0f);
	g_ui.gp.fn_AddPathArc (path, x, y + h - d, d, d, 90.0f, 90.0f);
	g_ui.gp.fn_ClosePathFigure (path);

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
// Flyout Popup Window (Win11 rounded hover card + 3 rings + Clean button)
// ---------------------------------------------------------------------------

static VOID _ui_apply_dwm_style (
	_In_ HWND hwnd,
	_In_ BOOLEAN is_dark
)
{
	DWORD corner_pref = 2; // DWMWCP_ROUND
	BOOL dark_val = is_dark ? TRUE : FALSE;

	if (!g_ui.fn_DwmSetWindowAttribute)
		return;

	g_ui.fn_DwmSetWindowAttribute (hwnd, 33, &corner_pref, sizeof (corner_pref));
	g_ui.fn_DwmSetWindowAttribute (hwnd, 20, &dark_val, sizeof (dark_val));
}

static VOID _ui_flyout_paint (
	_In_ HWND hwnd,
	_In_ HDC hdc_out
)
{
	RECT rc;
	HDC hdc;
	HBITMAP hbmp;
	HGDIOBJ old_bmp;
	GpGraphics* gp = NULL;
	LONG dpi;
	BOOLEAN is_dark;
	COLORREF clr_bg, clr_card, clr_border, clr_text, clr_muted, clr_track, clr_btn;
	HFONT f_title, f_pct, f_sub, f_btn;
	WCHAR buf[64];
	WCHAR s_used[32];
	INT pad, header_h, btn_h, card_top, card_h, w, h;
	INT ring_w, i;

	GetClientRect (hwnd, &rc);
	w = rc.right - rc.left;
	h = rc.bottom - rc.top;

	if (w <= 0 || h <= 0)
		return;

	dpi = _r_dc_getwindowdpi (hwnd);
	is_dark = _r_theme_isenabled ();

	clr_bg     = is_dark ? RGB (0x18, 0x1A, 0x20) : RGB (0xF5, 0xF7, 0xFA);
	clr_card   = is_dark ? RGB (0x20, 0x23, 0x2B) : RGB (0xFF, 0xFF, 0xFF);
	clr_border = is_dark ? RGB (0x34, 0x39, 0x47) : RGB (0xD8, 0xE0, 0xEC);
	clr_text   = is_dark ? RGB (0xF1, 0xF5, 0xF9) : RGB (0x0F, 0x17, 0x2A);
	clr_muted  = is_dark ? RGB (0x94, 0xA3, 0xB8) : RGB (0x64, 0x74, 0x8B);
	clr_track  = is_dark ? RGB (0x2F, 0x34, 0x41) : RGB (0xE2, 0xE8, 0xF0);
	clr_btn    = is_dark
		? (g_ui.flyout_btn_hover ? RGB (0x1D, 0x4E, 0xD8) : RGB (0x25, 0x63, 0xEB))
		: (g_ui.flyout_btn_hover ? RGB (0x1F, 0x29, 0x37) : RGB (0x11, 0x18, 0x27));

	hdc = CreateCompatibleDC (hdc_out);
	hbmp = CreateCompatibleBitmap (hdc_out, w, h);
	old_bmp = SelectObject (hdc, hbmp);

	_r_dc_fillrect (hdc, &rc, clr_bg);

	if (g_ui.gp.ready && g_ui.gp.fn_CreateFromHDC (hdc, &gp) == GP_OK && gp)
		g_ui.gp.fn_SetSmoothingMode (gp, GP_SMOOTHING_ANTIALIAS);

	f_title = _ui_create_font (dpi, 9, FW_SEMIBOLD);
	f_pct   = _ui_create_font (dpi, 10, FW_BOLD);
	f_sub   = _ui_create_font (dpi, 8, FW_NORMAL);
	f_btn   = _ui_create_font (dpi, 9, FW_SEMIBOLD);

	pad = _r_dc_getdpi (12, dpi);
	header_h = _r_dc_getdpi (22, dpi);
	btn_h = _r_dc_getdpi (30, dpi);

	if (gp)
		_ui_gp_round_rect (gp, 0.5f, 0.5f, (FLOAT)(w - 1), (FLOAT)(h - 1), (FLOAT)_r_dc_getdpi (8, dpi), 0, _ui_argb (255, clr_border), 1.0f);

	// Header
	{
		RECT r_hdr = { pad, pad - _r_dc_getdpi (2, dpi), w - pad, pad + header_h };
		_ui_draw_text (hdc, f_title, clr_text, L"Mem Reduct+", &r_hdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

		_r_str_printf (buf, RTL_NUMBER_OF (buf), L"\u5DE5\u4F5C\u96C6 %lu%%", g_ui.mem_info.system_cache.percent);
		_ui_draw_text (hdc, f_sub, clr_muted, buf, &r_hdr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
	}

	// 3-Ring Panel
	card_top = pad + header_h + _r_dc_getdpi (4, dpi);
	card_h = h - card_top - btn_h - pad * 2;

	if (gp)
	{
		_ui_gp_round_rect (
			gp,
			(FLOAT)pad,
			(FLOAT)card_top,
			(FLOAT)(w - pad * 2),
			(FLOAT)card_h,
			(FLOAT)_r_dc_getdpi (8, dpi),
			_ui_argb (255, clr_card),
			_ui_argb (255, clr_border),
			1.0f
		);
	}

	ring_w = (w - pad * 2) / 3;

	for (i = 0; i < 3; i++)
	{
		ULONG pct;
		COLORREF ring_clr;
		LPCWSTR title_s;
		WCHAR sub_s[48];
		INT col_x = pad + i * ring_w;
		FLOAT cx = (FLOAT)(col_x + ring_w / 2);
		FLOAT cy = (FLOAT)(card_top + _r_dc_getdpi (44, dpi));
		FLOAT rad = (FLOAT)_r_dc_getdpi (26, dpi);
		FLOAT sw = (FLOAT)_r_dc_getdpi (5, dpi);
		RECT r_pct, r_lbl, r_sub;

		if (i == 0)
		{
			pct = g_ui.mem_info.physical_memory.percent;
			ring_clr = _ui_ram_color (pct, g_ui.warn_level, g_ui.danger_level);
			title_s = L"\u7269\u7406\u5185\u5B58";
			_ui_format_gb (s_used, RTL_NUMBER_OF (s_used), g_ui.mem_info.physical_memory.used_bytes);
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"%s", s_used);
		}
		else if (i == 1)
		{
			pct = g_ui.mem_info.page_file.percent;
			ring_clr = _ui_vmem_color (pct, g_ui.warn_level, g_ui.danger_level);
			title_s = L"\u865A\u62DF\u5185\u5B58";
			_ui_format_gb (s_used, RTL_NUMBER_OF (s_used), g_ui.mem_info.page_file.used_bytes);
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"%s", s_used);
		}
		else
		{
			pct = g_ui.cpu_percent;
			ring_clr = _ui_cpu_color (pct);
			title_s = L"CPU";
			_r_str_printf (sub_s, RTL_NUMBER_OF (sub_s), L"\u7A7A\u95F2 %lu%%", 100 - (pct > 100 ? 100 : pct));
		}

		if (gp)
			_ui_gp_ring (gp, cx, cy, rad, sw, pct, _ui_argb (255, clr_track), _ui_argb (255, ring_clr));

		_r_str_printf (buf, RTL_NUMBER_OF (buf), L"%lu%%", pct);
		SetRect (&r_pct, col_x, (INT)(cy - _r_dc_getdpi (11, dpi)), col_x + ring_w, (INT)(cy + _r_dc_getdpi (11, dpi)));
		_ui_draw_text (hdc, f_pct, clr_text, buf, &r_pct, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		SetRect (&r_lbl, col_x, (INT)(cy + rad + _r_dc_getdpi (6, dpi)), col_x + ring_w, (INT)(cy + rad + _r_dc_getdpi (22, dpi)));
		_ui_draw_text (hdc, f_title, clr_text, title_s, &r_lbl, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		SetRect (&r_sub, col_x, (INT)(cy + rad + _r_dc_getdpi (22, dpi)), col_x + ring_w, (INT)(cy + rad + _r_dc_getdpi (38, dpi)));
		_ui_draw_text (hdc, f_sub, clr_muted, sub_s, &r_sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	}

	// Clean Memory button
	SetRect (&g_ui.flyout_btn_rect, pad, h - pad - btn_h, w - pad, h - pad);

	if (gp)
	{
		_ui_gp_round_rect (
			gp,
			(FLOAT)g_ui.flyout_btn_rect.left,
			(FLOAT)g_ui.flyout_btn_rect.top,
			(FLOAT)(g_ui.flyout_btn_rect.right - g_ui.flyout_btn_rect.left),
			(FLOAT)(g_ui.flyout_btn_rect.bottom - g_ui.flyout_btn_rect.top),
			(FLOAT)_r_dc_getdpi (7, dpi),
			_ui_argb (255, clr_btn),
			0,
			0.0f
		);
	}

	_ui_draw_text (hdc, f_btn, RGB (0xFF, 0xFF, 0xFF), L"\u4E00\u952E\u6E05\u7406\u5185\u5B58", &g_ui.flyout_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

	if (gp)
		g_ui.gp.fn_DeleteGraphics (gp);

	DeleteObject (f_title);
	DeleteObject (f_pct);
	DeleteObject (f_sub);
	DeleteObject (f_btn);

	BitBlt (hdc_out, 0, 0, w, h, hdc, 0, 0, SRCCOPY);

	SelectObject (hdc, old_bmp);
	DeleteObject (hbmp);
	DeleteDC (hdc);
}

static LRESULT CALLBACK _ui_flyout_wndproc (
	_In_ HWND hwnd,
	_In_ UINT msg,
	_In_ WPARAM wparam,
	_In_ LPARAM lparam
)
{
	switch (msg)
	{
		case WM_ERASEBKGND:
			return 1;

		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint (hwnd, &ps);

			if (hdc)
			{
				_ui_flyout_paint (hwnd, hdc);
				EndPaint (hwnd, &ps);
			}

			return 0;
		}

		case WM_MOUSEMOVE:
		{
			POINT pt = { (SHORT)LOWORD (lparam), (SHORT)HIWORD (lparam) };
			BOOLEAN hover = PtInRect (&g_ui.flyout_btn_rect, pt) ? TRUE : FALSE;

			if (hover != g_ui.flyout_btn_hover)
			{
				g_ui.flyout_btn_hover = hover;
				InvalidateRect (hwnd, &g_ui.flyout_btn_rect, FALSE);
			}

			return 0;
		}

		case WM_SETCURSOR:
		{
			if (g_ui.flyout_btn_hover)
			{
				SetCursor (LoadCursorW (NULL, IDC_HAND));
				return TRUE;
			}

			break;
		}

		case WM_LBUTTONDOWN:
		{
			POINT pt = { (SHORT)LOWORD (lparam), (SHORT)HIWORD (lparam) };

			if (PtInRect (&g_ui.flyout_btn_rect, pt) && g_ui.hwnd_main)
			{
				PostMessageW (g_ui.hwnd_main, WM_COMMAND, MAKEWPARAM (IDC_CLEAN, BN_CLICKED), 0);
				return 0;
			}

			break;
		}

		case WM_TIMER:
		{
			if (wparam == UI_FLYOUT_TIMER_ID)
			{
				POINT pt;
				RECT rc_win, rc_tray, rc_bridge;

				GetCursorPos (&pt);
				GetWindowRect (hwnd, &rc_win);
				InflateRect (&rc_win, 10, 10);

				rc_tray = g_ui.flyout_tray_rect;
				InflateRect (&rc_tray, 14, 20);

				rc_bridge.left = UI_MIN (rc_win.left, rc_tray.left);
				rc_bridge.right = UI_MAX (rc_win.right, rc_tray.right);
				rc_bridge.top = UI_MIN (rc_win.bottom - 12, rc_tray.top);
				rc_bridge.bottom = UI_MAX (rc_win.bottom, rc_tray.bottom);

				if (!PtInRect (&rc_win, pt) && !PtInRect (&rc_tray, pt) && !PtInRect (&rc_bridge, pt))
					_ui_flyout_hide ();

				return 0;
			}

			break;
		}
	}

	return DefWindowProcW (hwnd, msg, wparam, lparam);
}

VOID _ui_flyout_show (
	_In_ HWND hwnd_main,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
)
{
	NOTIFYICONIDENTIFIER niid = {0};
	RECT tray_rc = {0};
	POINT cursor_pt = {0};
	HMONITOR hmon;
	MONITORINFO mi = {0};
	LONG dpi;
	INT fw, fh, x, y;

	g_ui.hwnd_main = hwnd_main;
	g_ui.warn_level = warn_level;
	g_ui.danger_level = danger_level;

	if (!g_ui.flyout_registered)
	{
		WNDCLASSEXW wc = {0};

		wc.cbSize = sizeof (wc);
		wc.lpfnWndProc = &_ui_flyout_wndproc;
		wc.hInstance = _r_sys_getimagebase ();
		wc.hCursor = LoadCursorW (NULL, IDC_ARROW);
		wc.lpszClassName = UI_FLYOUT_CLASS;

		if (RegisterClassExW (&wc))
			g_ui.flyout_registered = TRUE;
	}

	if (!g_ui.hwnd_flyout && g_ui.flyout_registered)
	{
		g_ui.hwnd_flyout = CreateWindowExW (
			WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
			UI_FLYOUT_CLASS,
			L"",
			WS_POPUP,
			0, 0, 100, 100,
			hwnd_main,
			NULL,
			_r_sys_getimagebase (),
			NULL
		);
	}

	if (!g_ui.hwnd_flyout)
		return;

	niid.cbSize = sizeof (niid);
	niid.hWnd = hwnd_main;
	niid.guidItem = GUID_TrayIcon;

	if (FAILED (Shell_NotifyIconGetRect (&niid, &tray_rc)) || IsRectEmpty (&tray_rc))
	{
		GetCursorPos (&cursor_pt);
		SetRect (&tray_rc, cursor_pt.x - 16, cursor_pt.y - 16, cursor_pt.x + 16, cursor_pt.y + 16);
	}

	g_ui.flyout_tray_rect = tray_rc;

	hmon = MonitorFromRect (&tray_rc, MONITOR_DEFAULTTONEAREST);
	mi.cbSize = sizeof (mi);

	if (!GetMonitorInfoW (hmon, &mi))
		SystemParametersInfoW (SPI_GETWORKAREA, 0, &mi.rcWork, 0);

	dpi = _r_dc_getdpivalue (NULL, &tray_rc);
	fw = _r_dc_getdpi (296, dpi);
	fh = _r_dc_getdpi (202, dpi);

	x = (tray_rc.left + tray_rc.right - fw) / 2;
	y = tray_rc.top - fh - _r_dc_getdpi (8, dpi);

	if (y < mi.rcWork.top + 4)
		y = tray_rc.bottom + _r_dc_getdpi (8, dpi);

	if (x + fw > mi.rcWork.right - _r_dc_getdpi (8, dpi))
		x = mi.rcWork.right - fw - _r_dc_getdpi (8, dpi);

	if (x < mi.rcWork.left + _r_dc_getdpi (8, dpi))
		x = mi.rcWork.left + _r_dc_getdpi (8, dpi);

	if (y + fh > mi.rcWork.bottom - _r_dc_getdpi (8, dpi))
		y = mi.rcWork.bottom - fh - _r_dc_getdpi (8, dpi);

	_ui_apply_dwm_style (g_ui.hwnd_flyout, _r_theme_isenabled ());

	SetWindowPos (g_ui.hwnd_flyout, HWND_TOPMOST, x, y, fw, fh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
	g_ui.flyout_visible = TRUE;
	g_ui.flyout_btn_hover = FALSE;

	InvalidateRect (g_ui.hwnd_flyout, NULL, FALSE);
	SetTimer (g_ui.hwnd_flyout, UI_FLYOUT_TIMER_ID, 250, NULL);
}

VOID _ui_flyout_hide (
	VOID
)
{
	if (!g_ui.hwnd_flyout)
		return;

	KillTimer (g_ui.hwnd_flyout, UI_FLYOUT_TIMER_ID);
	ShowWindow (g_ui.hwnd_flyout, SW_HIDE);
	g_ui.flyout_visible = FALSE;
	g_ui.flyout_btn_hover = FALSE;
}

VOID _ui_flyout_redraw (
	VOID
)
{
	if (g_ui.hwnd_flyout && g_ui.flyout_visible && IsWindowVisible (g_ui.hwnd_flyout))
		InvalidateRect (g_ui.hwnd_flyout, NULL, FALSE);
}

// ---------------------------------------------------------------------------
// Main Window Modern UI (3 Circular Ring Cards + Cleanup Regions + Button)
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
	HBITMAP hbmp;
	HGDIOBJ old_bmp;
	GpGraphics* gp = NULL;
	LONG dpi;
	BOOLEAN is_dark;
	COLORREF clr_bg, clr_card, clr_border, clr_hint, clr_text, clr_muted, clr_track;
	COLORREF clr_btn, clr_accent, clr_cb_bg, clr_hover;
	HFONT f_card_title, f_pct, f_sub, f_sec, f_hint, f_cb, f_btn;
	INT w, h, pad, gap, card_w, card_h, reg_top, reg_h, btn_h, i;
	ULONG mask;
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
	clr_btn    = is_dark
		? (g_ui.hover_clean_btn ? RGB (0x1D, 0x4E, 0xD8) : RGB (0x25, 0x63, 0xEB))
		: (g_ui.hover_clean_btn ? RGB (0x1F, 0x29, 0x37) : RGB (0x11, 0x18, 0x27));

	hdc = CreateCompatibleDC (hdc_out);
	hbmp = CreateCompatibleBitmap (hdc_out, w, h);
	old_bmp = SelectObject (hdc, hbmp);

	_r_dc_fillrect (hdc, &rc, clr_bg);

	if (g_ui.gp.ready && g_ui.gp.fn_CreateFromHDC (hdc, &gp) == GP_OK && gp)
		g_ui.gp.fn_SetSmoothingMode (gp, GP_SMOOTHING_ANTIALIAS);

	f_card_title = _ui_create_font (dpi, 9, FW_SEMIBOLD);
	f_pct        = _ui_create_font (dpi, 12, FW_BOLD);
	f_sub        = _ui_create_font (dpi, 8, FW_NORMAL);
	f_sec        = _ui_create_font (dpi, 9, FW_SEMIBOLD);
	f_hint       = _ui_create_font (dpi, 8, FW_NORMAL);
	f_cb         = _ui_create_font (dpi, 9, FW_NORMAL);
	f_btn        = _ui_create_font (dpi, 10, FW_SEMIBOLD);

	pad = _r_dc_getdpi (12, dpi);
	gap = _r_dc_getdpi (10, dpi);
	btn_h = _r_dc_getdpi (36, dpi);
	card_w = (w - pad * 2 - gap * 2) / 3;
	card_h = _r_dc_getdpi (158, dpi);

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

		SetRect (&r_title, cx_left + _r_dc_getdpi (6, dpi), cy_top + _r_dc_getdpi (10, dpi), cx_left + card_w - _r_dc_getdpi (6, dpi), cy_top + _r_dc_getdpi (30, dpi));
		_ui_draw_text (hdc, f_card_title, clr_text, title_s, &r_title, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

		r_cx = (FLOAT)(cx_left + card_w / 2);
		r_cy = (FLOAT)(cy_top + _r_dc_getdpi (82, dpi));
		rad  = (FLOAT)_r_dc_getdpi (38, dpi);
		sw   = (FLOAT)_r_dc_getdpi (7, dpi);

		if (gp)
			_ui_gp_ring (gp, r_cx, r_cy, rad, sw, pct, _ui_argb (255, clr_track), _ui_argb (255, ring_clr));

		_r_str_printf (buf, RTL_NUMBER_OF (buf), L"%lu%%", pct);
		SetRect (&r_pct, cx_left, (INT)(r_cy - _r_dc_getdpi (14, dpi)), cx_left + card_w, (INT)(r_cy + _r_dc_getdpi (14, dpi)));
		_ui_draw_text (hdc, f_pct, clr_text, buf, &r_pct, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		SetRect (&r_sub, cx_left + _r_dc_getdpi (4, dpi), cy_top + card_h - _r_dc_getdpi (26, dpi), cx_left + card_w - _r_dc_getdpi (4, dpi), cy_top + card_h - _r_dc_getdpi (8, dpi));
		_ui_draw_text (hdc, f_sub, clr_muted, sub_s, &r_sub, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
	}

	// 2. Middle Card: Cleanup Regions (2x4 grid)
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
		INT hdr_h = _r_dc_getdpi (22, dpi);
		INT hint_y = reg_top + in_pad + hdr_h + _r_dc_getdpi (2, dpi);
		INT hint_h = _r_dc_getdpi (24, dpi);
		INT grid_y = hint_y + hint_h + _r_dc_getdpi (8, dpi);
		INT grid_w = w - (pad + in_pad) * 2;
		INT col_w = grid_w / 2;
		INT row_h = (reg_top + reg_h - in_pad - grid_y) / 4;
		RECT r_sec, r_hint;

		if (row_h < _r_dc_getdpi (22, dpi))
			row_h = _r_dc_getdpi (22, dpi);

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

	// 3. Bottom Full-Width Clean Button
	SetRect (&g_ui.clean_btn_rect, pad, h - pad - btn_h, w - pad, h - pad);

	if (gp)
	{
		_ui_gp_round_rect (
			gp,
			(FLOAT)g_ui.clean_btn_rect.left,
			(FLOAT)g_ui.clean_btn_rect.top,
			(FLOAT)(g_ui.clean_btn_rect.right - g_ui.clean_btn_rect.left),
			(FLOAT)(g_ui.clean_btn_rect.bottom - g_ui.clean_btn_rect.top),
			(FLOAT)_r_dc_getdpi (8, dpi),
			_ui_argb (255, clr_btn),
			0,
			0.0f
		);
	}

	_ui_draw_text (hdc, f_btn, RGB (0xFF, 0xFF, 0xFF), L"\u4E00\u952E\u6E05\u7406\u5185\u5B58", &g_ui.clean_btn_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

	if (gp)
		g_ui.gp.fn_DeleteGraphics (gp);

	DeleteObject (f_card_title);
	DeleteObject (f_pct);
	DeleteObject (f_sub);
	DeleteObject (f_sec);
	DeleteObject (f_hint);
	DeleteObject (f_cb);
	DeleteObject (f_btn);

	BitBlt (hdc_out, 0, 0, w, h, hdc, 0, 0, SRCCOPY);

	SelectObject (hdc, old_bmp);
	DeleteObject (hbmp);
	DeleteDC (hdc);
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

	if (new_reg != g_ui.hover_region || new_btn != g_ui.hover_clean_btn)
	{
		g_ui.hover_region = new_reg;
		g_ui.hover_clean_btn = new_btn;
		InvalidateRect (hwnd_main, NULL, FALSE);
	}
}

VOID _ui_main_mouseleave (
	_In_ HWND hwnd_main
)
{
	g_ui.tracking_mouse = FALSE;

	if (g_ui.hover_region != -1 || g_ui.hover_clean_btn)
	{
		g_ui.hover_region = -1;
		g_ui.hover_clean_btn = FALSE;
		InvalidateRect (hwnd_main, NULL, FALSE);
	}
}

BOOLEAN _ui_main_ishover (
	VOID
)
{
	return (g_ui.hover_clean_btn || (g_ui.hover_region >= 0 && _ui_region_is_enabled (g_ui.hover_region)));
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
	{
		PostMessageW (hwnd_main, WM_COMMAND, MAKEWPARAM (IDC_CLEAN, BN_CLICKED), 0);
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
// Dual-Line Scheme A Tray Icon (Top = RAM %, Bottom = CPU %)
// ---------------------------------------------------------------------------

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
	RECT rc_top, rc_bot, rc_sep;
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

	cpu_text_clr = _ui_cpu_color (cpu_percent);

	if (ram_percent > 99)
		ram_percent = 99;

	if (cpu_percent > 99)
		cpu_percent = 99;

	_r_str_fromulong (txt_ram, RTL_NUMBER_OF (txt_ram), ram_percent);
	_r_str_fromulong (txt_cpu, RTL_NUMBER_OF (txt_cpu), cpu_percent);

	w = config.icon_size.right;
	h = config.icon_size.bottom;
	half_h = h / 2;

	SetRect (&rc_top, 0, 0, w, half_h);
	SetRect (&rc_bot, 0, half_h, w, h);
	SetRect (&rc_sep, UI_MAX (2, w / 6), half_h, w - UI_MAX (2, w / 6), half_h + 1);

	lf.lfWeight = FW_BOLD;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = _r_config_getboolean (L"TrayUseAntialiasing", TRUE) ? CLEARTYPE_QUALITY : NONANTIALIASED_QUALITY;
	_r_str_copy (lf.lfFaceName, LF_FACESIZE, L"Segoe UI");

	lf.lfHeight = -UI_MAX (8, (INT)((FLOAT)h * 0.46f));
	hfont_top = CreateFontIndirectW (&lf);

	lf.lfHeight = -UI_MAX (8, (INT)((FLOAT)h * 0.44f));
	hfont_bot = CreateFontIndirectW (&lf);

	// Color DC
	prev_bmp = SelectObject (config.hdc, config.hbitmap);
	prev_mode = SetBkMode (config.hdc, TRANSPARENT);

	_app_drawbackground (
		config.hdc,
		bg_color,
		is_border ? ram_text_clr : bg_color,
		is_transparent ? ram_text_clr : bg_color,
		&config.icon_size,
		is_round
	);

	if (!is_transparent)
		_r_dc_fillrect (config.hdc, &rc_sep, RGB (0x64, 0x74, 0x8B));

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

	_app_drawbackground (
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
	g_ui.warn_level = DEFAULT_WARNING_LEVEL;
	g_ui.danger_level = DEFAULT_DANGER_LEVEL;

	_ui_gp_init ();

	g_ui.hdwm = LoadLibraryW (L"dwmapi.dll");

	if (g_ui.hdwm)
		g_ui.fn_DwmSetWindowAttribute = (PFN_DwmSetWindowAttribute)GetProcAddress (g_ui.hdwm, "DwmSetWindowAttribute");

	_ui_update_cpu ();
	_ui_main_layout (hwnd_main);
}

VOID _ui_uninit (
	VOID
)
{
	_ui_flyout_hide ();

	if (g_ui.hwnd_flyout)
	{
		DestroyWindow (g_ui.hwnd_flyout);
		g_ui.hwnd_flyout = NULL;
	}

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

	if (g_ui.hdwm)
	{
		FreeLibrary (g_ui.hdwm);
		g_ui.hdwm = NULL;
	}
}

VOID _ui_update_metrics (
	_In_ HWND hwnd_main,
	_In_ PR_MEMORY_INFO mem_info,
	_In_ ULONG cpu_percent
)
{
	g_ui.mem_info = *mem_info;
	g_ui.cpu_percent = cpu_percent;

	if (hwnd_main && IsWindowVisible (hwnd_main))
		InvalidateRect (hwnd_main, NULL, FALSE);

	_ui_flyout_redraw ();
}
