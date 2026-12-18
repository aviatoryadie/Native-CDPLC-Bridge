#pragma once
#include "Settings.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <cstdio>
namespace nativebridge {
struct SettingsView {bool loaded=false,ok=false;Settings settings;std::uint64_t savedSequence=0,failedSequence=0;std::string error,diagnosticError,exportPath;};
class SettingsService {
 struct Job {Settings settings;std::uint64_t sequence=0;bool diagnostic=false;std::string body;};
 std::filesystem::path root_;std::mutex mutex_;std::condition_variable cv_;std::deque<Job> queue_;SettingsView view_;bool stop_=false,accepting_=true;std::uint64_t next_=1;std::thread thread_;
 void run(){try{
  if(!portableDirectory(root_,true)||!safeFile(root_/L"settings.lock"))throw std::runtime_error("SETTINGS_DIRECTORY_UNWRITABLE");
  Handle lease(CreateFileW(longPath(root_/L"settings.lock").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));if(lease.h==INVALID_HANDLE_VALUE)throw std::runtime_error("SETTINGS_ALREADY_IN_USE");
  auto loaded=loadSettings(root_);{std::lock_guard lock(mutex_);view_.loaded=true;view_.ok=loaded.ok;view_.settings=loaded.settings;if(!loaded.ok)view_.error=loaded.reason;}
  for(;;){Job job;{std::unique_lock lock(mutex_);cv_.wait(lock,[&]{return stop_||!queue_.empty();});if(queue_.empty()&&stop_)break;job=std::move(queue_.front());queue_.pop_front();}
   if(job.diagnostic){auto reports=root_/L"Reports";bool ok=portableDirectory(reports,true);SYSTEMTIME utc{};GetSystemTime(&utc);char name[96]{};
    std::snprintf(name,sizeof(name),"Bridge-Diagnostic-%04u%02u%02u-%02u%02u%02u-%llu.txt",unsigned(utc.wYear),unsigned(utc.wMonth),unsigned(utc.wDay),unsigned(utc.wHour),unsigned(utc.wMinute),unsigned(utc.wSecond),static_cast<unsigned long long>(job.sequence));
    auto file=pathFromUtf8(name);if(ok){ok=false;for(unsigned attempt=0;attempt<32;++attempt){auto candidate=attempt?pathFromUtf8(std::string(name)+"-"+std::to_string(attempt)+".txt"):file;if(atomicText(reports,candidate.wstring(),job.body,false)){file=candidate;ok=true;break;}if(GetFileAttributesW(longPath(reports/candidate).c_str())==INVALID_FILE_ATTRIBUTES)break;}}
    std::lock_guard lock(mutex_);if(ok){auto utf8=(reports/file).u8string();view_.exportPath.assign(utf8.begin(),utf8.end());view_.diagnosticError.clear();}else view_.diagnosticError="DIAGNOSTIC_EXPORT_FAILED";
   }else{bool ok=saveSettings(root_,job.settings);std::lock_guard lock(mutex_);if(ok){view_.settings=std::move(job.settings);view_.savedSequence=job.sequence;view_.failedSequence=0;view_.ok=true;view_.error.clear();}else{view_.failedSequence=job.sequence;view_.error="SETTINGS_SAVE_FAILED";}}
  }
 }catch(const std::exception& e){std::lock_guard lock(mutex_);view_.loaded=true;view_.ok=false;view_.error=e.what();}catch(...){std::lock_guard lock(mutex_);view_.loaded=true;view_.ok=false;view_.error="SETTINGS_SERVICE_FAILED";}std::lock_guard lock(mutex_);accepting_=false;}
public:
 explicit SettingsService(std::filesystem::path root):root_(std::move(root)){thread_=std::thread([this]{run();});}
 ~SettingsService(){{std::lock_guard lock(mutex_);stop_=true;}cv_.notify_one();if(thread_.joinable())thread_.join();}
 SettingsView view(){std::lock_guard lock(mutex_);return view_;}
 std::uint64_t save(const Settings& settings){std::lock_guard lock(mutex_);if(stop_||!accepting_||!validSettings(settings)){view_.error="SETTINGS_SAVE_UNAVAILABLE_OR_INVALID";return 0;}
  std::erase_if(queue_,[](const auto& job){return !job.diagnostic;});if(queue_.size()>=16){view_.error="SETTINGS_QUEUE_BUSY";return 0;}auto id=next_++;queue_.push_back({settings,id,false,{}});cv_.notify_one();return id;
 }
 bool exportDiagnostic(std::string metadata){std::lock_guard lock(mutex_);if(stop_||!accepting_||queue_.size()>=16||metadata.size()>60000)return false;auto id=next_++;queue_.push_back({{},id,true,std::move(metadata)});cv_.notify_one();return true;}
};
}
