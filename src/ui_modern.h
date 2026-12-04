// Mem Reduct+ Modern UI & CPU Monitor Extension
// Pure Win32 + dynamic GDI+ Flat API (zero core memory-cleaning changes)

#pragma once

#include "main.h"

#define UI_FLYOUT_TIMER_ID 2048

// Lifecycle
VOID _ui_init (
	_In_ HWND hwnd_main
);

VOID _ui_uninit (
	VOID
);

// Lightweight CPU sampler (GetSystemTimes)
ULONG _ui_update_cpu (
	VOID
);

ULONG _ui_get_cpu (
	VOID
);

// Update cached metrics & repaint main window + flyout
VOID _ui_update_metrics (
	_In_ HWND hwnd_main,
	_In_ PR_MEMORY_INFO mem_info,
	_In_ ULONG cpu_percent
);

// Main window custom UI handlers
VOID _ui_main_layout (
	_In_ HWND hwnd_main
);

VOID _ui_main_paint (
	_In_ HWND hwnd_main,
	_In_ HDC hdc,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
);

VOID _ui_main_mousemove (
	_In_ HWND hwnd_main,
	_In_ INT x,
	_In_ INT y
);

VOID _ui_main_mouseleave (
	_In_ HWND hwnd_main
);

BOOLEAN _ui_main_lbuttondown (
	_In_ HWND hwnd_main,
	_In_ INT x,
	_In_ INT y
);

BOOLEAN _ui_main_ishover (
	VOID
);

// Dual-line Scheme A tray icon (RAM top / CPU bottom)
HICON _ui_iconcreate_dual (
	_In_ ULONG ram_percent,
	_In_ ULONG cpu_percent,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
);

// Tray hover flyout popup (3 circular rings + Clean Memory button)
VOID _ui_flyout_show (
	_In_ HWND hwnd_main,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
);

VOID _ui_flyout_hide (
	VOID
);

VOID _ui_flyout_redraw (
	VOID
);
