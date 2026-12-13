#pragma once
#include "Transport.h"
#include "CredentialStore.h"
#include <windows.h>
#include <winhttp.h>
#include <condition_variable>
#include <mutex>
#include <thread>
namespace nativebridge {
struct WinHttpApi {
 static constexpr auto Open=&::WinHttpOpen;
 static constexpr auto SetTimeouts=&::WinHttpSetTimeouts;
 static constexpr auto Connect=&::WinHttpConnect;
 static constexpr auto OpenRequest=&::WinHttpOpenRequest;
 static constexpr auto SetOption=&::WinHttpSetOption;
 static constexpr auto CloseHandle=&::WinHttpCloseHandle;
 static constexpr auto SendRequest=&::WinHttpSendRequest;
 static constexpr auto ReceiveResponse=&::WinHttpReceiveResponse;
 static constexpr auto QueryHeaders=&::WinHttpQueryHeaders;
 static constexpr auto ReadData=&::WinHttpReadData;
 static constexpr auto deadline=std::chrono::seconds(15);
};
template<class Api> class BasicHttpsTransport final:public Transport {
 std::string secret_;bool liveEnabled_;Provider provider_;
 struct Internet {HINTERNET value=nullptr;~Internet(){if(value)Api::CloseHandle(value);}};
 struct SecretForm {std::string value;~SecretForm(){if(!value.empty())SecureZeroMemory(value.data(),value.size());}};
public:
 explicit BasicHttpsTransport(std::string credential,bool liveEnabled=false,Provider provider=Provider::Hoppie):secret_(std::move(credential)),liveEnabled_(liveEnabled),provider_(provider){}
 ~BasicHttpsTransport(){if(!secret_.empty())SecureZeroMemory(secret_.data(),secret_.size());}
 bool prepare(const std::filesystem::path&)override{return !liveEnabled_||(!secret_.empty()&&validCredential(secret_));}
 TransportResult exchange(const Outbound& job,const std::atomic_bool& stop)override{
  if(!validProvider(provider_))return {Delivery::NotSubmitted,{},"INVALID_PROVIDER"}; if(!liveEnabled_)return {Delivery::NotSubmitted,{},"LIVE_TRANSPORT_DISABLED"};
  if(stop)return {Delivery::NotSubmitted,{},"STOPPED_BEFORE_SUBMISSION"};
  if(secret_.size()<1||secret_.size()>256)return {Delivery::NotSubmitted,{},"CREDENTIAL_REQUIRED"};
  SecretForm form{"logon="+formEncode(secret_)+"&from="+formEncode(job.from)+"&to="+formEncode(job.to)+"&type="+formEncode(job.type)+"&packet="+formEncode(job.packet)};auto& body=form.value;
  std::wstring agent=L"AOXNativeHoppieBridge/";for(char c:std::string_view(Version))agent+=wchar_t(c);
  Internet session{Api::Open(agent.c_str(),WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
  if(!session.value)return {Delivery::NotSubmitted,{},"HTTP_SESSION_FAILED"};
  if(!Api::SetTimeouts(session.value,15000,15000,15000,15000))return {Delivery::NotSubmitted,{},"HTTP_TIMEOUT_CONFIGURATION_FAILED"};
  Internet connection{Api::Connect(session.value,providerHost(provider_),INTERNET_DEFAULT_HTTPS_PORT,0)};
  if(!connection.value)return {Delivery::NotSubmitted,{},"HTTP_CONNECTION_SETUP_FAILED"};
  HINTERNET request=Api::OpenRequest(connection.value,L"POST",L"/acars/system/connect.html",nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE);
  if(!request)return {Delivery::NotSubmitted,{},"HTTP_REQUEST_SETUP_FAILED"};
  DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  if(!Api::SetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects))){Api::CloseHandle(request);return {Delivery::NotSubmitted,{},"HTTP_REDIRECT_POLICY_FAILED"};}
  std::mutex mutex;std::condition_variable cv;bool done=false;HINTERNET active=request;
  // Independent deadline closes ONLY this request. No SDK calls or caller-thread I/O.
  std::thread watchdog;try{watchdog=std::thread([&]{std::unique_lock lock(mutex);auto until=std::chrono::steady_clock::now()+Api::deadline;
   while(!done&&!stop&&std::chrono::steady_clock::now()<until)cv.wait_for(lock,std::chrono::milliseconds(20));
   if(!done&&active){auto closing=active;active=nullptr;lock.unlock();Api::CloseHandle(closing);}
  });}catch(...){Api::CloseHandle(request);return {Delivery::NotSubmitted,{},"WATCHDOG_START_FAILED_BEFORE_SUBMISSION"};}
  TransportResult result{Delivery::Uncertain,{},"DELIVERY_UNCERTAIN"};
  try{
   if(stop){result={Delivery::NotSubmitted,{},"STOPPED_BEFORE_SUBMISSION"};}
   else if(Api::SendRequest(request,L"Content-Type: application/x-www-form-urlencoded\r\n",DWORD(-1),body.data(),DWORD(body.size()),DWORD(body.size()),0)&&Api::ReceiveResponse(request,nullptr)){
    DWORD status=0,size=sizeof(status);
    if(Api::QueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX)&&status==200){
     std::string response;char chunk[4096];DWORD count=0;bool complete=false;
     while(Api::ReadData(request,chunk,sizeof(chunk),&count)){
      if(!count){complete=true;break;}if(response.size()+count>65536)break;response.append(chunk,count);
     }
     if(complete&&parse(response).valid)result={Delivery::Accepted,std::move(response),"SERVER_ACCEPTED_NOT_CDU_RECEIPT"};
     else result.reason="RESPONSE_INCOMPLETE_OR_INVALID_DELIVERY_UNCERTAIN";
    }else result.reason="HTTP_STATUS_"+std::to_string(status)+"_DELIVERY_UNCERTAIN";
   }else result.reason="WINHTTP_ERROR_"+std::to_string(GetLastError())+"_DELIVERY_UNCERTAIN";
  }catch(...){result={Delivery::Uncertain,{},"TRANSPORT_EXCEPTION_DELIVERY_UNCERTAIN"};}
  {std::lock_guard lock(mutex);done=true;}cv.notify_all();watchdog.join();
  {std::lock_guard lock(mutex);if(active){Api::CloseHandle(active);active=nullptr;}}
  SecureZeroMemory(body.data(),body.size());return result;
 }
};
using HttpsTransport=BasicHttpsTransport<WinHttpApi>;
}
