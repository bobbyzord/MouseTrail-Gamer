# MouseTrail Gamer v2.3.0 — technical disclosure

No vendor certification. Requests for v2.1.0 refer to a different binary and behavior.

This unsigned asInvoker Windows x64 application draws cosmetic cursor trails on an independent click-through layered GDI+ window using GetCursorPos and UpdateLayeredWindow. It does not inject DLLs, automate input, read game memory or use drivers. It obtains the foreground PID with GetForegroundWindow and GetWindowThreadProcessId, matching it to executable names using Toolhelp TH32CS_SNAPPROCESS approximately every 250 ms. User preferences and optional autorun are stored in HKCU. Only the selected foreground programs are enabled by default. Other apps can be enabled globally with predefined exclusions. Names can change or collide. Focus detection is not instantaneous. A selected game on one monitor can remain focused while the pointer moves to another monitor.

The tray process remains active when drawing stops. An optional persistent marker can remain visible without a trail in eligible windows. The settings preview uses a simulated path and checks pointer position for hover while visible. Use Exit completely before launching protected games without explicit clearance. Inclusion in presets does not mean a publisher permits use.

As in v2.2, the app uses Windows.Web.Http on startup by default (optional) and on manual request. It queries the public GitHub releases/latest API for bobbyzord/MouseTrail-Gamer and may download a newer stable MouseTrail-Gamer.exe via GitHub HTTPS and its CDN. No process names, cursor data or user configuration are sent. The updater checks the GitHub asset size and SHA-256 digest using Windows.Security.Cryptography, then replaces its own executable on exit, retaining a .bak. This trusts GitHub and repository maintainers. No independent code signature.

CI exercises policy functions, version comparison, digest acceptance and rejection and a real Win32 overlay with fictional names. The source/import audit covers selected APIs, not all runtime behavior or WinRT activity. It cannot certify compatibility. No live game or anti-cheat test. Review the exact release hash, source and AUDIT.json before use.

Based on Reggie Chang's MIT MouseTrail-Windows. See LICENSE.
