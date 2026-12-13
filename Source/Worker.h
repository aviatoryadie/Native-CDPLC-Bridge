#pragma once
#include "DurableStore.h"
#include "Transport.h"
#include <condition_variable>
#include <future>
#include <memory>
#include <mutex>
#include <thread>
namespace nativebridge {
struct HeldMessage {std::uint64_t id;std::string from,to,type;Delivery delivery;};
struct WorkerStatus {std::string reason="STARTING",lastTransportReason,lastTransportType;size_t pending=0,uncertain=0,inbox=0;std::uint64_t accepted=0,receiveGaps=0,outboundAccepted=0,pollAttempts=0,pingAttempts=0,outboundAttempts=0;bool ready=false,linked=false;};
class Worker {
 struct Command {enum Kind {Send,Ack,Retry,Advance,FastPoll,Link,Archive} kind=Send;Outbound job;size_t cursor=0;std::promise<std::uint64_t> result;};
 std::filesystem::path root_;std::unique_ptr<Transport> transport_;std::chrono::milliseconds spacing_;std::string callsign_;bool autoPoll_=false,autoLink_=false,holdRecovered_=false;
 std::atomic_bool stop_{false},exited_{false};std::mutex mutex_;std::condition_variable cv_;std::deque<Command> commands_;WorkerStatus status_;std::optional<Receipt> inbox_;std::vector<HeldMessage> held_;std::uint64_t heldHash_=0;std::thread thread_;
 void publish(const DurableStore& store,const std::string& reason){std::lock_guard lock(mutex_);status_.ready=store.healthy();if(!status_.ready)status_.linked=false;status_.reason=store.healthy()?reason:store.reason();status_.pending=store.state().jobs.size();status_.inbox=store.state().responses.size();status_.receiveGaps=store.state().receiveGaps;status_.uncertain=0;for(auto& j:store.state().jobs)if(j.delivery==Delivery::Uncertain)++status_.uncertain;
  const Receipt* first=nullptr;for(const auto& r:store.state().responses)if(callsign_.empty()||r.recipient==callsign_){first=&r;break;}
  if(!first)inbox_.reset();else if(!inbox_||inbox_->id!=first->id||inbox_->cursor!=first->cursor)inbox_=*first;
  std::uint64_t hash=14695981039346656037ULL;for(const auto& j:store.state().jobs)if(j.delivery==Delivery::Uncertain||j.delivery==Delivery::NotSubmitted){hash^=j.id;hash*=1099511628211ULL;hash^=unsigned(j.delivery);hash*=1099511628211ULL;}
  if(hash!=heldHash_){heldHash_=hash;held_.clear();for(const auto& j:store.state().jobs)if(j.delivery==Delivery::Uncertain||j.delivery==Delivery::NotSubmitted)held_.push_back({j.id,j.from,j.to,j.type,j.delivery});}
 }
 void run(){
  try{
   DurableStore store(root_);if(store.healthy()&&holdRecovered_&&!store.holdRecovered())throw std::runtime_error("RECOVERY_HOLD_SAVE_FAILED");publish(store,store.reason());if(store.healthy()&&!transport_->prepare(root_))throw std::runtime_error("CREDENTIAL_CONFIGURATION_FAILED");auto next=Time{},nextLink=Time{};PollSchedule schedule;unsigned random=GetTickCount();bool linked=false,firstLink=autoLink_;
   if(autoPoll_&&store.state().armedCallsign==callsign_)schedule.firstOutboundAccepted(std::chrono::steady_clock::now());
   while(!stop_){
    std::deque<Command> work;{std::unique_lock lock(mutex_);cv_.wait_for(lock,std::chrono::milliseconds(10),[&]{return stop_||!commands_.empty();});if(stop_)break;work.swap(commands_);}
    for(auto& command:work){std::uint64_t value=0;
     if(store.healthy()){if(command.kind==Command::Link){firstLink=true;nextLink=Time{};value=1;}else if(command.kind==Command::Archive)value=store.archiveHeld(command.job.id);else if(command.kind==Command::FastPoll){schedule.expedite(std::chrono::steady_clock::now());value=1;}else if(command.kind==Command::Send)value=store.enqueue(command.job.from,command.job.to,command.job.type,command.job.packet);
      else if(command.kind==Command::Ack)value=store.acknowledge(command.job.id);else if(command.kind==Command::Advance)value=store.advance(command.job.id,command.cursor);else value=store.retryDefinite(command.job.id);}
     if(value)publish(store,command.kind==Command::Send?"OUTBOUND_COMMITTED":command.kind==Command::Archive?"HELD_REQUEST_ARCHIVED_NO_RETRANSMISSION":command.kind==Command::Link?"LINK_TEST_REQUESTED":command.kind==Command::FastPoll?"POLL_HINT_ACCEPTED":command.kind==Command::Ack||command.kind==Command::Advance?"INBOX_ACKNOWLEDGED":"DEFINITE_NON_SUBMISSION_REQUEUED");
     else publish(store,command.kind==Command::Send?store.operation():"ACK_OR_RETRY_NOT_ELIGIBLE");command.result.set_value(value);
    }
    if(!store.healthy()){publish(store,store.reason());continue;}if(std::chrono::steady_clock::now()<next)continue;
    auto now=std::chrono::steady_clock::now();if(autoLink_&&!callsign_.empty()&&now>=nextLink&&(firstLink||(!linked&&store.state().armedCallsign!=callsign_))){bool queued=false;for(const auto& j:store.state().jobs)if(j.type=="ping"&&j.from==callsign_)queued=true;if(!queued)store.enqueue(callsign_,"SERVER","ping","LINK TEST");firstLink=false;random=random*1664525u+1013904223u;nextLink=now+std::chrono::seconds(45+random%31);}
    if(autoPoll_&&schedule.due(now)){if(store.enqueuePoll(callsign_)){random=random*1664525u+1013904223u;schedule.completed(now,random);}}
    if(!store.healthy()){publish(store,store.reason());continue;}auto job=store.eligible(callsign_);if(!job){if(!store.state().jobs.empty())publish(store,store.heldReason());continue;}
    if(!store.begin(job->id)){publish(store,store.reason());continue;}
    {std::lock_guard lock(mutex_);if(job->type=="ping")++status_.pingAttempts;else if(job->type=="poll")++status_.pollAttempts;else ++status_.outboundAttempts;}publish(store,"REQUEST_IN_FLIGHT");TransportResult result;
    try{result=transport_->exchange(*job,stop_);}catch(...){result={Delivery::Uncertain,{},"TRANSPORT_EXCEPTION_DELIVERY_UNCERTAIN"};}
    if(!store.finish(job->id,result.delivery,result.response)){publish(store,"COMMIT_OR_RESPONSE_FAILURE_RESTART_REQUIRED");{std::lock_guard lock(mutex_);status_.ready=false;status_.linked=false;}break;}
    if(result.delivery==Delivery::Accepted&&job->type!="poll"&&job->type!="ping"){schedule.firstOutboundAccepted(std::chrono::steady_clock::now());schedule.expedite(std::chrono::steady_clock::now());}
    linked=result.delivery==Delivery::Accepted;{std::lock_guard lock(mutex_);status_.linked=linked;status_.lastTransportReason=result.reason;status_.lastTransportType=job->type;if(linked){++status_.accepted;if(job->type!="ping"&&job->type!="poll")++status_.outboundAccepted;}}
    publish(store,result.reason);next=std::chrono::steady_clock::now()+spacing_;
   }
  }catch(const std::exception& e){std::lock_guard lock(mutex_);status_.ready=false;status_.linked=false;status_.reason=e.what();}catch(...){std::lock_guard lock(mutex_);status_.ready=false;status_.linked=false;status_.reason="WORKER_EXCEPTION_RESTART_REQUIRED";}
  std::deque<Command> abandoned;{std::lock_guard lock(mutex_);exited_=true;status_.linked=false;abandoned.swap(commands_);}for(auto& command:abandoned)command.result.set_value(0);
 }
 std::future<std::uint64_t> post(Command command){auto future=command.result.get_future();{std::lock_guard lock(mutex_);if(stop_||exited_||commands_.size()>=64){if(!stop_&&!exited_)status_.reason="COMMAND_MAILBOX_FULL";command.result.set_value(0);return future;}commands_.push_back(std::move(command));}cv_.notify_one();return future;}
public:
 Worker(std::filesystem::path root,std::unique_ptr<Transport> transport,std::chrono::milliseconds spacing=std::chrono::seconds(5),std::string callsign={},bool autoPoll=false,bool autoLink=false,bool holdRecovered=false):root_(std::move(root)),transport_(std::move(transport)),spacing_(spacing),callsign_(std::move(callsign)),autoPoll_(autoPoll),autoLink_(autoLink),holdRecovered_(holdRecovered){if(!transport_)throw std::invalid_argument("TRANSPORT_REQUIRED");thread_=std::thread([this]{run();});}
 ~Worker(){stop_=true;cv_.notify_all();if(thread_.joinable())thread_.join();}
 void requestStop(){stop_=true;cv_.notify_all();}bool finished()const{return exited_;}
 WorkerStatus status(){std::lock_guard lock(mutex_);return status_;}
 std::optional<Receipt> inbox(){std::lock_guard lock(mutex_);return inbox_;}
 std::vector<HeldMessage> held(){std::lock_guard lock(mutex_);return held_;}
 std::future<std::uint64_t> send(Outbound job){Command c;c.job=std::move(job);return post(std::move(c));}
 std::future<std::uint64_t> acknowledge(std::uint64_t receiptId){Command c;c.kind=Command::Ack;c.job.id=receiptId;return post(std::move(c));}
 std::future<std::uint64_t> advance(std::uint64_t receiptId,size_t cursor){Command c;c.kind=Command::Advance;c.job.id=receiptId;c.cursor=cursor;return post(std::move(c));}
 std::future<std::uint64_t> retryDefinite(std::uint64_t id){Command c;c.kind=Command::Retry;c.job.id=id;return post(std::move(c));}
 std::future<std::uint64_t> requestFastPoll(){Command c;c.kind=Command::FastPoll;return post(std::move(c));}
 std::future<std::uint64_t> requestLink(){Command c;c.kind=Command::Link;return post(std::move(c));}
 std::future<std::uint64_t> archiveHeld(std::uint64_t id){Command c;c.kind=Command::Archive;c.job.id=id;return post(std::move(c));}
};
}
