// Mem Reduct+ Modern UI & CPU Monitor Extension
// Pure Win32 + dynamic GDI+ Flat API (zero core memory-cleaning changes)

#pragma once

#include "main.h"

#define UI_STATUS_TIMER_ID 2049

// Lifecycle
VOID _ui_init (
	_In_ HWND hwnd_main
);

VOID _ui_uninit (
	VOID
);

// Free the cached back buffer (called when the window goes to the tray)
VOID _ui_release_cache (
	VOID
);

// Repaint the window border of every visible window of this process with a
// shade that matches the dark cards (the routine dark theme uses a dark red)
VOID _ui_fix_borders (
	VOID
);

// Start a cleaning run as if the primary button had been clicked (keyboard
// activation). Returns FALSE when the button is already busy.
BOOLEAN _ui_trigger_clean (
	_In_ HWND hwnd_main
);

// Keyboard focus state of the main window, drives the focus ring
VOID _ui_main_focus (
	_In_ HWND hwnd_main,
	_In_ BOOLEAN is_focused
);

// Lightweight CPU sampler (GetSystemTimes)
ULONG _ui_update_cpu (
	VOID
);

ULONG _ui_get_cpu (
	VOID
);

// Update cached metrics & repaint main window
VOID _ui_update_metrics (
	_In_ HWND hwnd_main,
	_In_ PR_MEMORY_INFO mem_info,
	_In_ ULONG cpu_percent
);

// Clean status visual feedback on the Clean button
VOID _ui_notify_cleaned (
	_In_ HWND hwnd_main,
	_In_ ULONG64 freed_bytes
);

// Cleanup progress: start a run (counts the stages the given mask will execute)
VOID _ui_clean_begin (
	_In_opt_ HWND hwnd_main,
	_In_ ULONG mask
);

// Cleanup progress: one cleanup stage finished, advance the thin progress line
VOID _ui_clean_stage (
	_In_opt_ HWND hwnd_main
);

VOID _ui_on_timer (
	_In_ HWND hwnd_main,
	_In_ UINT_PTR timer_id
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

// Dual-line full-size squircle tray icon (RAM top / CPU bottom)
HICON _ui_iconcreate_dual (
	_In_ ULONG ram_percent,
	_In_ ULONG cpu_percent,
	_In_ ULONG warn_level,
	_In_ ULONG danger_level
);
