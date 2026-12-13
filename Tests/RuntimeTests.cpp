#include "../Source/Worker.h"
#include "../Source/HttpsTransport.h"
#include <fstream>
#include <iostream>
using namespace nativebridge;
struct FakeState {std::atomic<unsigned> calls=0;std::atomic_bool busy=false,release=false;std::thread::id caller;};
class Fake:public Transport {
 std::shared_ptr<FakeState> state_;std::vector<TransportResult> results_;
public:
 Fake(std::shared_ptr<FakeState> state,std::vector<TransportResult> results):state_(state),results_(std::move(results)){}
 TransportResult exchange(const Outbound&,const std::atomic_bool& stop)override{
  state_->caller=std::this_thread::get_id();auto n=state_->calls.fetch_add(1);state_->busy=true;
  while(!stop&&!state_->release)std::this_thread::sleep_for(std::chrono::milliseconds(1));
  if(stop)return {Delivery::Uncertain,{},"STOP_DURING_REQUEST_UNCERTAIN"};
  if(n<results_.size()){if(results_[n].reason=="THROW")throw std::runtime_error("SYNTHETIC_TRANSPORT_FAULT");return results_[n];}return {Delivery::Accepted,"ok","SERVER_ACCEPTED_NOT_CDU_RECEIPT"};
 }
};
template<class F>bool wait(F f){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(8);do{if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}while(std::chrono::steady_clock::now()<until);return false;}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("runtime check "+std::to_string(checks));};
 try{
 if(argc!=2)return 2;auto parent=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(parent);
 const auto durable=parent/L"durable";std::uint64_t first=0,second=0;
 {DurableStore s(durable);check(s.healthy());DurableStore competitor(durable);check(!competitor.healthy());check(competitor.reason()=="STORE_ALREADY_OWNED_OR_LOCK_FAILED");
  first=s.enqueue("TEST1","ATC","cpdlc","/data2/1//NE/TEST");second=s.enqueue("TEST1","DSP","telex","WX");check(first==1&&second==2);check(s.begin(first));}
 {DurableStore s(durable);check(s.healthy());check(s.state().jobs[0].delivery==Delivery::Uncertain);check(!s.retryDefinite(first));check(s.eligible()->id==second);
  check(s.begin(second));check(s.finish(second,Delivery::Accepted,"ok {DSP telex {METAR TEST}}"));check(s.state().responses.size()==1);}
 {DurableStore s(durable);check(s.healthy());check(s.state().jobs.size()==1);check(s.state().responses[0].wire=="ok {DSP telex {METAR TEST}}");check(!s.acknowledge(999));check(s.acknowledge(s.state().responses.front().id));check(!s.acknowledge(1));
  for(int n=0;n<300;++n){auto id=s.enqueue("A","B","telex","LONG HISTORY");check(id!=0);check(s.begin(id));check(s.finish(id,Delivery::Accepted,"ok"));}check(s.state().jobs.size()==1);check(s.state().responses.empty());}
 auto crash=parent/L"save-failure";
 {DurableStore s(crash);check(s.healthy());auto id=s.enqueue("A","B","telex","x");check(s.begin(id));s.failNextCommit();check(!s.finish(id,Delivery::Accepted,"ok"));check(!s.healthy());check(s.reason()=="INJECTED_COMMIT_FAILURE");}
 {DurableStore s(crash);check(s.healthy());check(s.state().jobs.front().delivery==Delivery::Uncertain);}
 auto retry=parent/L"retry";
 {DurableStore s(retry);auto id=s.enqueue("A","B","telex","x");check(s.begin(id));check(s.finish(id,Delivery::NotSubmitted));check(!s.eligible());check(s.retryDefinite(id));check(s.eligible()->id==id);}
 {std::fstream file(retry/L"store.bin",std::ios::binary|std::ios::in|std::ios::out);char x=0;file.read(&x,1);x^=127;file.seekp(0);file.write(&x,1);}
 {DurableStore s(retry);check(!s.healthy());check(!s.reason().empty());}
 {DurableStore s(parent/L"capacity");check(s.healthy());
  check(!s.enqueue("A","B","unsupported","x"));check(s.operation()=="INVALID_OUTBOUND_MESSAGE");
  for(unsigned n=0;n<128;++n)check(s.enqueue("A","B","telex","x")!=0);check(!s.enqueue("A","B","telex","full"));check(s.operation()=="OUTBOUND_QUEUE_FULL");
  auto job=s.eligible();check(job.has_value());check(s.begin(job->id));check(s.finish(job->id,Delivery::Accepted,"ok"));check(s.enqueue("A","B","telex","RESUMED")!=0);
 }
 auto inbox=parent/L"inbox-capacity";
 {DurableStore s(inbox);check(s.healthy());for(unsigned n=0;n<256;++n){auto id=s.enqueue("A","B","telex","x");check(id!=0);check(s.begin(id));check(s.finish(id,Delivery::Accepted,"ok {B telex {X}}"));}
  check(s.enqueue("A","B","telex","WAIT")!=0);check(!s.eligible());check(s.state().responses.size()==256);check(s.acknowledge(s.state().responses.front().id));check(!s.acknowledge(1));check(s.state().responses.size()==255);check(s.eligible().has_value());
 }
 {DurableStore s(inbox);check(s.healthy());check(s.state().responses.size()==255);check(s.eligible().has_value());}
 {DurableStore s(parent/L"cpdlc-order");check(s.healthy());auto firstId=s.enqueue("A","ATC","cpdlc","FIRST");check(s.begin(firstId));check(s.finish(firstId,Delivery::Uncertain));
  check(s.enqueue("A","ATC","cpdlc","DEPENDENT")!=0);check(!s.eligible());check(std::string(s.heldReason())=="CPDLC_DEPENDENCY_HELD");auto independent=s.enqueue("A","DSP","telex","INDEPENDENT");check(s.eligible()->id==independent);
 }
 auto state=std::make_shared<FakeState>();
 {std::vector<TransportResult> replies{{Delivery::Uncertain,{},"TIMEOUT_DELIVERY_UNCERTAIN"},{Delivery::Accepted,"ok {DSP telex {RECEIVED}}","SERVER_ACCEPTED_NOT_CDU_RECEIPT"}};
  Worker worker(parent/L"worker",std::make_unique<Fake>(state,replies),std::chrono::milliseconds(0));check(wait([&]{return worker.status().ready;}));
  Outbound a{0,"A","ATC","cpdlc","FIRST"};check(worker.send(a).get()!=0);check(wait([&]{return state->busy.load();}));
  Outbound b{0,"A","DSP","telex","SECOND"};auto future=worker.send(b);check(future.wait_for(std::chrono::milliseconds(15))==std::future_status::timeout);
  check(worker.status().reason=="REQUEST_IN_FLIGHT");state->release=true;check(future.get()!=0);
  check(wait([&]{return worker.status().accepted==1;}));check(worker.status().uncertain==1);check(worker.status().inbox==1);check(state->calls==2);check(state->caller!=std::this_thread::get_id());
  check(worker.inbox().has_value());auto receipt=worker.inbox()->id;check(worker.inbox()->wire=="ok {DSP telex {RECEIVED}}");check(worker.acknowledge(receipt).get()==1);check(worker.acknowledge(receipt).get()==0);check(wait([&]{return worker.status().inbox==0;}));
 }
 {DurableStore s(parent/L"worker");check(s.healthy());check(s.state().jobs.size()==1);check(s.state().jobs[0].delivery==Delivery::Uncertain);check(s.state().responses.empty());}
 auto cancel=std::make_shared<FakeState>();
 {Worker worker(parent/L"cancellation",std::make_unique<Fake>(cancel,std::vector<TransportResult>{}));check(wait([&]{return worker.status().ready;}));check(worker.send({0,"A","B","telex","CANCEL"}).get()!=0);check(wait([&]{return cancel->busy.load();}));}
 {DurableStore s(parent/L"cancellation");check(s.healthy());check(s.state().jobs[0].delivery==Delivery::Uncertain);}
 {Worker worker(retry,std::make_unique<Fake>(std::make_shared<FakeState>(),std::vector<TransportResult>{}));
  check(wait([&]{return worker.status().reason!="STARTING"&& !worker.status().ready;}));check(worker.send({0,"A","B","telex","NOT SENT"}).get()==0);check(!worker.status().ready);}
 auto notSent=std::make_shared<FakeState>();notSent->release=true;
 {Worker worker(parent/L"worker-retry",std::make_unique<Fake>(notSent,std::vector<TransportResult>{{Delivery::NotSubmitted,{},"SETUP_FAILED_NO_SUBMISSION"}}),std::chrono::milliseconds(0));
  check(wait([&]{return worker.status().ready;}));auto id=worker.send({0,"A","B","telex","TRY"}).get();check(id!=0);check(wait([&]{return worker.status().reason=="DEFINITE_NON_SUBMISSION_RETRY_REQUIRED";}));check(notSent->calls==1);
  check(worker.retryDefinite(id).get()==1);check(wait([&]{return worker.status().accepted==1;}));check(notSent->calls==2);check(worker.status().pending==0);
 }
 auto fault=std::make_shared<FakeState>();fault->release=true;
 {Worker worker(parent/L"worker-fault",std::make_unique<Fake>(fault,std::vector<TransportResult>{{Delivery::Uncertain,{},"THROW"}}),std::chrono::milliseconds(0));check(wait([&]{return worker.status().ready;}));
  check(worker.send({0,"A","ATC","cpdlc","FIRST"}).get()!=0);check(wait([&]{return worker.status().uncertain==1;}));check(worker.send({0,"A","DSP","telex","SECOND"}).get()!=0);check(wait([&]{return worker.status().accepted==1;}));check(fault->calls==2);
 }
 std::atomic_bool stopping=false;HttpsTransport disabled("SYNTHETIC_NOT_A_REAL_CREDENTIAL");check(disabled.exchange({0,"A","B","telex","x"},stopping).reason=="LIVE_TRANSPORT_DISABLED");
 std::cout<<"RUNTIME_CHECKS="<<checks<<" PASS; LIVE_HTTP_REQUESTS=0; SYNTHETIC_PRIVATE_STORES_ONLY\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
