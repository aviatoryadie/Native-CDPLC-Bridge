#include "../Source/Adapter.h"
#include <iostream>
#include <source_location>
using namespace nativebridge;
struct Trace {std::atomic<unsigned> calls=0,polls=0;std::atomic_bool dependentSent=false;};
class PersistentTransport:public Transport {
 std::shared_ptr<Trace> trace_;
public:
 explicit PersistentTransport(std::shared_ptr<Trace> t):trace_(t){}
 TransportResult exchange(const Outbound& j,const std::atomic_bool& stopping)override{
  auto n=++trace_->calls;
  for(unsigned i=0;i<(n%9==0?40u:1u)&&!stopping;++i)std::this_thread::sleep_for(std::chrono::milliseconds(1));
  if(stopping)return {Delivery::Uncertain,{},"CANCELLED_UNCERTAIN"};
  if(j.packet=="DEPENDENT")trace_->dependentSent=true;
  if(j.packet=="HOLD FIRST")throw std::runtime_error("SYNTHETIC_HELPER_FAULT");
  if(j.type=="poll"){++trace_->polls;return {Delivery::Accepted,"ok {ATC cpdlc {/data2/8//NE/TEST}} {DSP telex {POLL REPLY}}","SERVER_ACCEPTED_NOT_CDU_RECEIPT"};}
  if(n%17==0)return {Delivery::Uncertain,{},"SYNTHETIC_OUTAGE_UNCERTAIN"};
  return {Delivery::Accepted,"ok {DSP telex {BUSY PERIOD REPLY}}","SERVER_ACCEPTED_NOT_CDU_RECEIPT"};
 }
};
template<class F>bool await(F f,int seconds=12){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);while(std::chrono::steady_clock::now()<end){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location location=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("persistent check "+std::to_string(checks)+" line "+std::to_string(location.line()));};try{
 if(argc!=2)return 2;std::filesystem::path root=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(root.parent_path());auto trace=std::make_shared<Trace>();
 static_assert(std::chrono::steady_clock::is_steady);
 {
 Worker engine(root,std::make_unique<PersistentTransport>(trace),std::chrono::milliseconds(15),"TEST1",true);Worker* original=&engine;
 check(await([&]{return engine.status().ready;}));
 check(engine.send({0,"TEST1","ATC","cpdlc","HOLD FIRST"}).get()!=0);check(await([&]{return engine.status().uncertain==1;}));
 check(engine.send({0,"TEST1","ATC","cpdlc","DEPENDENT"}).get()!=0);
 auto drain=[&]{auto r=engine.inbox();if(r)check(engine.advance(r->id,r->cursor).get()==1);};
 for(unsigned n=0;n<500;++n){check(&engine==original);check(await([&]{drain();return engine.status().pending<100;}));auto queued=engine.send({0,"TEST1","DSP","telex","INDEPENDENT "+std::to_string(n)});check(queued.wait_for(std::chrono::seconds(5))==std::future_status::ready);check(queued.get()!=0);}
 check(await([&]{drain();auto s=engine.status();return s.pending==s.uncertain+1;}));check(!trace->dependentSent);check(engine.status().uncertain>=1);
 check(await([&]{drain();return !engine.inbox();}));
 // Exercise the real monotonic schedule in this same engine, not a shortened test clock.
 check(await([&]{drain();return trace->polls>=1;},30));
 check(await([&]{drain();auto s=engine.status();return !engine.inbox()&&s.pending==s.uncertain+1;}));check(!trace->dependentSent);check(&engine==original);check(engine.status().ready);
 engine.requestStop();check(await([&]{return engine.finished();}));
 }
 {DurableStore store(root);check(store.healthy());check(store.state().armedCallsign=="TEST1");check(store.state().responses.empty());check(!store.eligible("OTHER"));check(store.state().jobs.size()<128);}
 std::cout<<"PERSISTENT_CHECKS="<<checks<<" PASS; ENGINE_INSTANCES=1; ROOT_RESETS=0; LIVE_REQUESTS=0; SCHEDULED_POLLS="<<trace->polls<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
