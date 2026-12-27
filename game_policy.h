#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cwctype>

namespace gamer {
inline bool EqualName(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::towlower(a[i]) != std::towlower(b[i])) return false;
    return true;
}
inline std::wstring Trim(std::wstring value) {
    while (!value.empty() && std::iswspace(value.front())) value.erase(value.begin());
    while (!value.empty() && std::iswspace(value.back())) value.pop_back();
    return value;
}
inline std::wstring Normalize(std::wstring value) {
    value = Trim(value);
    if (value.size() >= 2 && value.front() == L'"' && value.back() == L'"')
        value = Trim(value.substr(1, value.size() - 2));
    if (value.empty() || value.size() > 251) return {};
    for (wchar_t c : value)
        if (c < 32 || std::wstring(L"\\/:*?\"<>|").find(c) != std::wstring::npos) return {};
    if (value.size() < 4 || !EqualName(value.substr(value.size() - 4), L".exe"))
        value += L".exe";
    if (value.size() <= 4 || EqualName(value, L"MouseTrail-Gamer.exe") ||
        EqualName(value, L"MouseTrail.exe") || EqualName(value, L"MouseTrailModoGamer.exe")) return {};
    return value;
}
inline bool Contains(const std::vector<std::wstring>& list, const std::wstring& name) {
    return std::any_of(list.begin(), list.end(), [&](const std::wstring& x) { return EqualName(x, name); });
}
inline bool AddUnique(std::vector<std::wstring>& list, const std::wstring& value) {
    std::wstring normalized = Normalize(value);
    if (normalized.empty() || Contains(list, normalized)) return false;
    list.push_back(normalized);
    return true;
}
inline std::vector<std::wstring> Defaults() {
    return {L"Overwatch.exe", L"Marvel.exe", L"Marvel-Win64-Shipping.exe",
        L"MarvelRivals_Launcher.exe", L"FortniteLauncher.exe",
        L"FortniteClient-Win64-Shipping.exe", L"FortniteClient-Win64-Shipping_EAC_EOS.exe",
        L"FortniteClient-Win64-Shipping_BE.exe", L"cod.exe", L"VALORANT.exe",
        L"VALORANT-Win64-Shipping.exe"};
}
inline std::vector<std::wstring> Blocked(const std::vector<std::wstring>& list,
                                         const std::vector<std::wstring>& running) {
    std::vector<std::wstring> result;
    for (const auto& name : list)
        if (Contains(running, name) && !Contains(result, name)) result.push_back(name);
    return result;
}
inline bool AllowOverlay(bool enabled, bool snapshotOk, const std::vector<std::wstring>& blocked) {
    return enabled && snapshotOk && blocked.empty();
}
}

namespace gamer {
inline std::vector<std::wstring> Games(){
    return {L"Wow.exe",L"WowClassic.exe",L"WowClassicT.exe",L"ffxiv_dx11.exe",L"ffxiv.exe",
        L"PathOfExile.exe",L"PathOfExile_x64.exe",L"PathOfExileSteam.exe",L"PathOfExile_x64Steam.exe",
        L"PathOfExile2.exe",L"PathOfExile2Steam.exe",L"PathOfExile2_x64.exe",L"PathOfExile2_x64Steam.exe",
        L"Diablo IV.exe",L"Diablo III64.exe",L"Diablo III.exe",L"D2R.exe"};
}
inline bool Selected(const std::vector<std::wstring>& games,const std::wstring& focus,bool desktop){
    return !focus.empty() && (Contains(games,focus) || (desktop && !Contains(Defaults(),focus)));
}
}
