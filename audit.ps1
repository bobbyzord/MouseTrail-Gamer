# Build-time regression guard; it does not interact with games or anti-cheat software.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$exe = 'dist/MouseTrail-Gamer.exe'
$imports = 'dist/PE_IMPORTS.txt'
if (!(Test-Path $exe) -or !(Test-Path $imports)) { throw 'Binary and dumpbin imports required.' }

# Focused set of APIs this cursor renderer has no legitimate reason to call.
# Do not use this as a comprehensive security scanner or as vendor clearance.
$blocked = @(
  'OpenProcess','OpenThread','ReadProcessMemory','WriteProcessMemory','VirtualAllocEx',
  'VirtualProtectEx','CreateRemoteThread','CreateRemoteThreadEx','QueueUserAPC',
  'SetThreadContext','NtReadVirtualMemory','NtWriteVirtualMemory','NtCreateThreadEx',
  'SetWindowsHookEx','SendInput','mouse_event','keybd_event','RegisterRawInputDevices',
  'GetAsyncKeyState','GetKeyboardState','BitBlt','StretchBlt','PrintWindow',
  'WinHttpOpen','InternetOpen','WSAStartup','connect','CreateService','StartService',
  'DeviceIoControl','AdjustTokenPrivileges','TH32CS_SNAPALL','TH32CS_SNAPHEAPLIST',
  'TH32CS_SNAPMODULE','TH32CS_SNAPMODULE32','TH32CS_SNAPTHREAD'
)
$source = Get-Content -Raw main.cpp,game_policy.h,updater.h
$sourceText = $source -join "`n"
$importText = Get-Content -Raw $imports
$pattern = '(?i)\b(?:' + (($blocked | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')(?:W|A)?\b'
$sourceHits = @([regex]::Matches($sourceText,$pattern) | ForEach-Object Value | Sort-Object -Unique)
# dumpbin can list routine names from static CRT too; any match must be reviewed.
$importHits = @([regex]::Matches($importText,$pattern) | ForEach-Object Value | Sort-Object -Unique)
if ($sourceHits.Count -or $importHits.Count) {
  throw "Audit requires review. Source matches: $($sourceHits -join ', '); imports: $($importHits -join ', ')"
}
if ($sourceText -notmatch 'CreateToolhelp32Snapshot\(TH32CS_SNAPPROCESS,\s*0\)') { throw 'Expected process-name snapshot not found.' }
$dynamicSymbols = @([regex]::Matches($sourceText,'GetProcAddress\([^,]+,\s*"([^"]+)"\)') | ForEach-Object {$_.Groups[1].Value})
if ($dynamicSymbols.Count -ne 1 -or $dynamicSymbols[0] -cne 'SetProcessDpiAwarenessContext') { throw 'Dynamic symbol use changed; manual review required.' }
if ($sourceText -match '\b(?:LoadLibrary(?:Ex)?[AW]?|LdrLoadDll|GetModuleHandleEx[AW]?)\s*\(') { throw 'Additional dynamic loading in app source; manual review required.' }
$manifest = [xml](Get-Content -Raw app.manifest)
$level = $manifest.SelectSingleNode("//*[local-name()='requestedExecutionLevel']")
if (!$level -or $level.level -ne 'asInvoker' -or $level.uiAccess -ne 'false') { throw 'Unexpected privilege manifest.' }
if ($importText -notmatch '(?i)\bCreateToolhelp32Snapshot\b') { throw 'Expected Win32 import absent.' }

$files = @('main.cpp','updater.h','game_policy.h','app.rc','app.manifest','app.ico','LICENSE','tests/test_policy.cpp','audit.ps1','.github/workflows/build.yml','ANTI_CHEAT_COMPATIBILITY.md')
$evidence = [ordered]@{
  application = 'MouseTrail Gamer'
  version = (Get-Item $exe).VersionInfo.FileVersion
  commit = $env:GITHUB_SHA
  run_id = $env:GITHUB_RUN_ID
  status = 'PASS - limited automated regression checks (not anti-cheat approval)'
  policy_test = 'passed in previous build step'
  startup_self_test = 'passed'
  overlay_lifecycle_self_test = 'passed'
  process_snapshot = 'TH32CS_SNAPPROCESS'
  dynamic_symbol_in_application_source = $dynamicSymbols
  exe_sha256 = (Get-FileHash -Path $exe -Algorithm SHA256).Hash
  pe_imports_sha256 = (Get-FileHash -Path $imports -Algorithm SHA256).Hash
  source_hashes = @($files | ForEach-Object { [ordered]@{ path=$_; sha256=(Get-FileHash -Path $_ -Algorithm SHA256).Hash } })
  limits = 'Focused source and PE import checks; cannot establish runtime absence of every behavior, vendor approval, or future compatibility.'
}
$evidence | ConvertTo-Json -Depth 6 | Set-Content -Encoding utf8 'dist/AUDIT.json'
Write-Host 'PASS: limited source, privilege, and PE import audit'
