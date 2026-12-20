#include "../game_policy.h"
#include <iostream>
#include <cstdlib>
using namespace gamer;
void check(bool ok, const char* msg) {
    if (!ok) { std::cerr << "FAIL: " << msg << "\n"; std::exit(1); }
    std::cout << "PASS: " << msg << "\n";
}
int main() {
    const auto defaults = Defaults();
    check(!Contains(defaults,L"ffxiv_dx11.exe") && !Contains(defaults,L"ffxiv.exe"),"FFXIV allowed by default");
    check(Blocked(defaults,{L"ffxiv_dx11.exe"}).empty(),"FFXIV alone");
    check(Blocked(defaults,{L"OVERWATCH.EXE",L"ffxiv_dx11.exe"}).size()==1,"case insensitive match with FFXIV open");
    check(Blocked(defaults,{L"cod.exe",L"VALORANT-Win64-Shipping.exe"}).size()==2,"multiple simultaneous games");
    check(Blocked(defaults,{L"myOverwatch.exe",L"cod.exe.bak"}).empty(),"exact executable match only");
    check(!AllowOverlay(true,false,{}),"monitor failure is fail closed");
    check(!AllowOverlay(false,true,{}),"manual pause");
    check(!AllowOverlay(true,true,{L"cod.exe"}),"game blocks overlay");
    check(AllowOverlay(true,true,{}),"all games closed permits effect");
    check(Normalize(L"  TestGame  ")==L"TestGame.exe","manual name normalization");
    check(Normalize(L"\"test.EXE\"")==L"test.EXE","quoted name");
    check(Normalize(L"C:\\Games\\game.exe").empty(),"manual path forbidden");
    check(Normalize(L"MouseTrail-Gamer.exe").empty(),"self blocking forbidden");
    check(Normalize(L".exe").empty(),"empty basename forbidden");
    std::vector<std::wstring> custom;
    check(AddUnique(custom,L"notepad"),"add a user selected process");
    check(!AddUnique(custom,L"NOTEPAD.EXE"),"duplicate ignored");
    check(Blocked(custom,{L"notepad.exe"}).size()==1,"custom block works");
    custom.clear();
    check(Blocked(custom,{L"notepad.exe",L"Overwatch.exe"}).empty(),"empty custom list permits all games");
    check(AllowOverlay(true,true,Blocked(defaults,{L"ffxiv_dx11.exe"})),"FFXIV returns overlay");
    return 0;
}
