# MouseTrail Gamer 2.1 — technical compatibility review
**Review status: NOT APPROVED / NOT CERTIFIED by any anti-cheat vendor.**

## Purpose and scope

MouseTrail Gamer is a portable decorative Windows cursor trail application for Windows 10/11 x64. It is derived from Reggie Chang's MIT-licensed MouseTrail-Windows (https://github.com/changymon/MouseTrail-Windows); attribution and license are retained. It does not show game information, perform player actions, automate gameplay, alter games, or interact with anti-cheat software. This document requests a compatibility review, not an exception to enforcement or disclosure of detection details.

The repository is private. Source, binary and evidence can be provided directly to verified vendor staff upon request, with the maintainer's authorization. No personal information or game account credentials are required.

## Architecture and data access

| Area | Design |
| --- | --- |
| Rendering | Independent, click-through desktop Win32 layered window, GDI+ renderer; `UpdateLayeredWindow` updates the app's own surface. No attachment to a game window or render pipeline. |
| Input | `GetCursorPos` obtains desktop coordinates while the decorative renderer is active. No global input hooks, synthetic inputs or automation. A single position query can also occur when the user opens the tray context menu. |
| Process enumeration | Windows Toolhelp `CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)` and `Process32FirstW/Process32NextW` read the system process list; only executable names are retained in the app's memory. No game-process handles, module enumeration or game memory access. |
| Storage | User configuration under HKCU Software\\MouseTrailGamer; optional user-controlled HKCU Run entry for this executable. Existing MouseTrail effect settings may be read once for migration. No admin privileges or service. |
| Networking | No application network communication or telemetry. |
| Permissions | Native user-mode app, manifest `asInvoker`, no UIAccess, no kernel driver; unsigned executable. |
| Policy | User-selected exact case-insensitive executable names. On match or failed process enumeration, overlay is destroyed, rendering timer cancelled and GDI surfaces released. The tray process continues its ordinary process list polling, approximately every 500 ms. This is an app preference, not detection avoidance. |

Names and polling are not guarantees: an application can start before the next check, can use a different executable name, and the background process remains present while the effect is paused. **For protected games without explicit vendor clearance, completely exit the application manually before launching the game; reopen manually after the session.** The settings button and tray menu provide "Encerrar totalmente" (Exit completely). FFXIV is excluded from the initial block list solely at the maintainer's preference; this is not Square Enix permission.

## Validation evidence

The Windows build workflow compiles native x64 C++ with MSVC, then runs:
- 19 policy tests: default exclusions, FFXIV configuration, multiple blocked apps, exact matching, manual pause, conservative failure handling, duplicate inputs, normalization.
- `--self-test`: reads only the ordinary Windows process list; no UI or registry changes.
- `--self-test-overlay`: an explicitly invoked test using fictional sample application names, a real Win32 window, GDI surface and timer. Verifies active → blocked → still blocked → active → snapshot failure → active → manual pause transitions; checks stopped window, timer, surfaces, and trail state. Does not start a game, change user preferences, sample cursor positions, or interact with anti-cheat software.
- `audit.ps1`: focused regression checks on C++ source, expected manifest, dynamic symbol usage and native PE import output from MSVC's dumpbin. Reports SHA-256 for binary and relevant source files.

The artifact provides `PE_IMPORTS.txt`, `AUDIT.json`, `SHA256.txt`, this document, README and LICENSE. Check the reported commit and build run before review. A successful check is **not** a malware guarantee, proof of all runtime behavior, reproducible-build attestation, digital signature or anti-cheat clearance. No live protected game was used for validation. Further offline Windows UI testing and manual review are recommended. Policy and compatibility can change over time.

## Request to vendor

Please confirm whether this decorative desktop application, as described, is permitted alongside your protected titles. If direct coexistence is not supported, please clarify whether fully exiting it before launching a protected title is the recommended policy. If you have a formal compatibility review or software submission process, please provide its official instructions. We can supply the exact binary, source and technical evidence privately. We do not ask for detection details, guaranteed immunity, or weakening of protections.

## Reference material
- Microsoft Toolhelp: https://learn.microsoft.com/en-us/windows/win32/api/tlhelp32/nf-tlhelp32-createtoolhelp32snapshot
- BattlEye FAQ: https://www.battleye.com/support/faq/
- Easy Anti-Cheat: https://www.easy.ac/
- Epic Fortnite third-party software support: https://www.epicgames.com/help/c-34254770/c-40491939/a15028164
- Riot third-party policy: https://support.riotgames.com/en-us/riot/events/third-party-applications
- Blizzard anti-cheating agreement: https://www.blizzard.com/en-us/legal/cd5930c0-2784-420c-a23d-1e0d6ff8599b/anti-cheating-agreement
- Marvel Rivals prohibited software notice: https://www.marvelrivals.com/guide/1214569/
- Activision policy: https://support.activision.com/articles/call-of-duty-security-and-enforcement-policy
- Square Enix: https://na.finalfantasyxiv.com/lodestone/topics/detail/68f4c4d3bdea34f732ee8db3425122b8b8d6ec3b
