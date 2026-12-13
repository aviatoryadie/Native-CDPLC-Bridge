#include "../Source/Adapter.h"
#include "../Source/CredentialStore.h"
#include <iostream>
using namespace nativebridge;
class Loopback:public Transport {
public:
 TransportResult exchange(const Outbound& j,const std::atomic_bool&)override{
  return {Delivery::Accepted,j.type=="ping"?"ok":"ok {ATC cpdlc {/data2/2/1/WU/CLIMB@FL350}} {DSP telex {WX@GOOD}}","SERVER_ACCEPTED_NOT_CDU_RECEIPT"};
 }
};
template<class F>bool until(F f){auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);while(std::chrono::steady_clock::now()<end){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(2));}return false;}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("adapter check "+std::to_string(checks));};try{
 if(argc!=2)return 2;auto root=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(root);
 auto json=dictionary("{\"to\":\"ATC\",\"type\":\"cpdlc\",\"packet\":\"/data2/1//N/LOGON\\nTEST\"}");check(json.has_value());check(json->at("packet")=="/data2/1//N/LOGON\nTEST");
 check(dictionary("{'to':'ATC','type':'telex','packet':'TEST'}").has_value());
 for(auto bad:{"{'to':'A','to':'B'}","{}junk","[]","{'packet':false}","{'x':'\\uD800'}","{'x':'\\uDC00'}","{'x':'\\q'}","{'x':'x',}"})check(!dictionary(bad));
 check(dictionary("{\"x\":\"\\uD83D\\uDE80\"}")->at("x")=="\xF0\x9F\x9A\x80");check(dictionary("{\"x\":"+quote("A\n\\\"B")+"}")->at("x")=="A\n\\\"B");
 {DurableStore s(root/L"credentials");check(s.healthy());check(!loadCredential(root/L"credentials"));check(saveCredential(root/L"credentials","SYNTHETIC-ONLY-123"));check(loadCredential(root/L"credentials")=="SYNTHETIC-ONLY-123");check(!saveCredential(root/L"credentials","BAD\nCODE"));}
 {
 Worker worker(root/L"adapter",std::make_unique<Loopback>(),std::chrono::milliseconds(0),"TEST1");Adapter adapter;AdapterFields f;adapter.start("TEST1");
 check(until([&]{adapter.pump(worker,f);return worker.status().ready;}));check(!f.ready);
 check(worker.send({0,"TEST1","SERVER","ping","LINK"}).get()!=0);check(until([&]{adapter.pump(worker,f);return f.ready==1;}));
 f.to="ATC";f.type="cpdlc";f.packet="/data2/1//N/LOGON";++f.generation;
 check(until([&]{adapter.pump(worker,f);return !f.inPacket.empty()&&f.packet.empty();}));check(f.from=="ATC");check(f.inType=="cpdlc");check(f.inPacket=="/data2/2/1/WU/CLIMB@FL350");check(f.origin=="response");check(f.arrivals==1);
 f.clear=1;check(until([&]{adapter.pump(worker,f);return f.from=="DSP";}));check(f.inPacket=="WX@GOOD");check(f.clear==0);check(f.arrivals==2);
 f.clear=1;check(until([&]{adapter.pump(worker,f);return f.inPacket.empty();}));check(worker.status().inbox==0);
 auto before=worker.status().accepted;
 f.legacy="{'from':'TEST1','to':'ATC','type':'telex','packet':'LEGACY'}";++f.generation;check(until([&]{adapter.pump(worker,f);return f.legacy.empty()&&worker.status().accepted>before;}));
 f.sendCallsign="OTHER";f.to="ATC";f.type="cpdlc";f.packet="DO NOT SEND";++f.generation;before=worker.status().accepted;
 adapter.pump(worker,f);check(f.ready==0);check(adapter.reason()=="STOP_TO_CHANGE_CALLSIGN");check(worker.status().accepted==before);check(until([&]{return worker.finished();}));
 worker.requestStop();check(until([&]{return worker.finished();}));adapter.stop(f);check(!f.ready&&f.callsign.empty());
 }
 {DurableStore s(root/L"polls");check(s.healthy());check(!s.enqueuePoll("A"));auto id=s.enqueue("A","SERVER","ping","LINK");check(s.begin(id));check(s.finish(id,Delivery::Accepted,"ok"));check(!s.enqueuePoll("A"));
  id=s.enqueue("A","SERVER","ping","LINK");check(s.begin(id));check(s.finish(id,Delivery::Uncertain));check(s.state().jobs.empty());check(s.state().receiveGaps==0);
  id=s.enqueue("A","ATC","cpdlc","LOGON");check(s.begin(id));check(s.finish(id,Delivery::Accepted,"ok"));check(s.enqueuePoll("A"));auto poll=s.eligible("A");check(poll->type=="poll");check(s.begin(poll->id));check(s.finish(poll->id,Delivery::Uncertain));check(s.state().receiveGaps==1);check(s.state().jobs.empty());
  check(s.enqueuePoll("A"));id=s.enqueue("B","ATC","cpdlc","NEW FLIGHT");check(s.begin(id));check(s.finish(id,Delivery::Accepted,"ok"));check(s.enqueuePoll("B"));check(s.eligible("B")->from=="B");
 }
 std::cout<<"ADAPTER_CHECKS="<<checks<<" PASS; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
