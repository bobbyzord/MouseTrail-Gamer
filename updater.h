#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Headers.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Security.Cryptography.Core.h>
#include <winrt/Windows.Storage.Streams.h>
#include <atomic>
#include <array>
#include <thread>
#pragma comment(lib,"windowsapp.lib")
namespace updates {
using Version = std::array<unsigned,3>;
constexpr Version current{2,3,0};
inline Version parse(std::wstring s){
    if(s.empty() || s[0]!=L'v') throw 1;
    size_t i=1;
    Version v{};
    for(unsigned j=0;j<3;++j){
        size_t start=i;
        while(i<s.size() && s[i]>=L'0' && s[i]<=L'9'){
            if(i-start>=5) throw 1;
            v[j]=10*v[j]+unsigned(s[i++]-L'0');
        }
        if(i==start || (i-start>1 && s[start]==L'0') || v[j]>65535) throw 1;
        if(j<2 && (i==s.size() || s[i++]!=L'.')) throw 1;
    }
    if(i!=s.size()) throw 1;
    return v;
}
using namespace winrt::Windows;
inline auto& payload=*new std::vector<unsigned char>();
enum State { idle, checking, latest, ready, failed };
inline std::atomic<State> state{idle};
inline bool automatic=true, manual=false;
inline bool verify(Storage::Streams::IBuffer const& data,std::wstring const& digest){
    using namespace Security::Cryptography;
    auto sha=Security::Cryptography::Core::HashAlgorithmProvider::OpenAlgorithm(L"SHA256");
    auto hex=CryptographicBuffer::EncodeToHexString(sha.HashData(data));
    return digest.size()==71 && digest.substr(0,7)==L"sha256:" &&
        _wcsicmp(hex.c_str(),digest.c_str()+7)==0;
}
inline bool selfTest(){
    winrt::init_apartment();
    auto data=Security::Cryptography::CryptographicBuffer::ConvertStringToBinary(
        L"abc",Security::Cryptography::BinaryStringEncoding::Utf8);
    bool ok=verify(data,L"sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") &&
        !verify(data,L"sha256:"+std::wstring(64,L'0')) && parse(L"v2.10.0")>current &&
        parse(L"v2.1.9")<current && parse(L"v2.3.0")==current;
    try{parse(L"v3.0.0-beta");return false;}catch(...){return ok;}
}
inline State fetch(){
    Web::Http::HttpClient http;
    http.DefaultRequestHeaders().UserAgent().ParseAdd(L"MouseTrail-Gamer/2.3.0");
    auto json=Data::Json::JsonObject::Parse(http.GetStringAsync(Foundation::Uri(
        L"https://api.github.com/repos/bobbyzord/MouseTrail-Gamer/releases/latest")).get());
    std::wstring tag(json.GetNamedString(L"tag_name"));
    if(json.GetNamedBoolean(L"draft") || json.GetNamedBoolean(L"prerelease")) return failed;
    if(parse(tag)<=current) return latest;
    auto assets=json.GetNamedArray(L"assets");
    for(auto const& value:assets){
        auto a=value.GetObject();
        if(a.GetNamedString(L"name")!=L"MouseTrail-Gamer.exe") continue;
        auto size=a.GetNamedNumber(L"size");
        if(size<4096 || size>32*1024*1024) return failed;
        std::wstring url=L"https://github.com/bobbyzord/MouseTrail-Gamer/releases/download/"+tag+L"/MouseTrail-Gamer.exe";
        if(std::wstring(a.GetNamedString(L"browser_download_url"))!=url) return failed;
        std::wstring digest(a.GetNamedString(L"digest"));
        auto buf=http.GetBufferAsync(Foundation::Uri(url)).get();
        if(buf.Length()!=size || !verify(buf,digest)) return failed;
        winrt::com_array<uint8_t> bytes;
        Security::Cryptography::CryptographicBuffer::CopyToByteArray(buf,bytes);
        if(bytes[0]!='M'||bytes[1]!='Z') return failed;
        payload.assign(bytes.begin(),bytes.end());
        return ready;
    }
    return failed;
}
inline void begin(bool requested){
    manual=manual||requested;
    if(state==checking || state==ready) return;
    state=checking;
    try{
        std::thread([]{
            State result=failed;
            try{winrt::init_apartment();result=fetch();winrt::uninit_apartment();}catch(...){}
            state=result;
        }).detach();
    }catch(...){state=failed;}
}
inline const wchar_t* message(){
    switch(state.load()){
    case checking:return L"Verificando o GitHub…";
    case latest:return L"Versão atualizada";
    case ready:return automatic||manual?L"Pronta • instale ao encerrar":L"Atualização suspensa";
    case failed:return L"Falha ao verificar. Tente novamente.";
    default:return L"Atualização automática desligada";
    }
}
// Keep verified bytes in memory until exit. Never launch a staged file.
inline bool install(){
    if(state!=ready || !(automatic||manual)) return true;
    wchar_t path[32768]={};
    if(!GetModuleFileNameW(nullptr,path,32768)) return false;
    auto temp=std::wstring(path)+L"."+std::to_wstring(GetCurrentProcessId())+L".part";
    auto old=std::wstring(path)+L".bak";
    HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    bool ok=WriteFile(file,payload.data(),DWORD(payload.size()),&written,nullptr) &&
        written==payload.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if(ok && MoveFileExW(path,old.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        if(MoveFileExW(temp.c_str(),path,MOVEFILE_WRITE_THROUGH)) return true;
        MoveFileW(old.c_str(),path);
    }
    DeleteFileW(temp.c_str());
    return false;
}
}
