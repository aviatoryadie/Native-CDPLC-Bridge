#include <windows.h>
using HINTERNET=void*;using INTERNET_PORT=unsigned short;
#include <atomic>
#include <string>
#include <cstring>
#include <algorithm>
#include <mutex>
struct Request {int kind=0;std::string body,response;size_t offset=0;};static std::atomic<unsigned> requests=0;static std::mutex bodyMutex;static std::string lastBody,lastHost;
extern "C" __declspec(dllexport) HINTERNET WINAPI WinHttpOpen(LPCWSTR,DWORD,LPCWSTR,LPCWSTR,DWORD){return new Request{1,{},{},0};}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpSetTimeouts(HINTERNET,int,int,int,int){return TRUE;}
extern "C" __declspec(dllexport) HINTERNET WINAPI WinHttpConnect(HINTERNET,LPCWSTR host,INTERNET_PORT,DWORD){{std::lock_guard lock(bodyMutex);lastHost.clear();while(*host)lastHost+=char(*host++);}return new Request{2,{},{},0};}
extern "C" __declspec(dllexport) HINTERNET WINAPI WinHttpOpenRequest(HINTERNET,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR,LPCWSTR*,DWORD){return new Request{3,{},{},0};}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpSetOption(HINTERNET,DWORD,LPVOID,DWORD){return TRUE;}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpCloseHandle(HINTERNET h){delete static_cast<Request*>(h);return TRUE;}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpSendRequest(HINTERNET h,LPCWSTR,DWORD,LPVOID data,DWORD n,DWORD,DWORD_PTR){auto& r=*static_cast<Request*>(h);r.body.assign(static_cast<char*>(data),n);{std::lock_guard lock(bodyMutex);lastBody=r.body;}r.response=r.body.find("type=ping")!=r.body.npos?"ok":"ok {ATC cpdlc {/data2/12//NE/TEST@FL350}} {DSP telex {NATIVE TEST REPLY}}";++requests;return TRUE;}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpReceiveResponse(HINTERNET,LPVOID){return TRUE;}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpQueryHeaders(HINTERNET,DWORD,LPCWSTR,LPVOID out,LPDWORD,LPDWORD){*static_cast<DWORD*>(out)=200;return TRUE;}
extern "C" __declspec(dllexport) BOOL WINAPI WinHttpReadData(HINTERNET h,LPVOID data,DWORD capacity,LPDWORD read){auto& r=*static_cast<Request*>(h);size_t n=std::min(size_t(capacity),r.response.size()-r.offset);std::memcpy(data,r.response.data()+r.offset,n);r.offset+=n;*read=DWORD(n);return TRUE;}
extern "C" __declspec(dllexport) unsigned MockRequestCount(){return requests;}
extern "C" __declspec(dllexport) void MockLastBody(char* out,int capacity){std::lock_guard lock(bodyMutex);if(capacity<=0)return;size_t n=std::min(lastBody.size(),size_t(capacity-1));std::memcpy(out,lastBody.data(),n);out[n]=0;}
extern "C" __declspec(dllexport) void MockLastHost(char* out,int capacity){std::lock_guard lock(bodyMutex);if(capacity<=0)return;size_t n=std::min(lastHost.size(),size_t(capacity-1));std::memcpy(out,lastHost.data(),n);out[n]=0;}
