#include "../Source/BridgeCore.h"
#include <iostream>
#include <stdexcept>
using namespace nativebridge;
int main(){unsigned checks=0;auto check=[&](bool ok){++checks;if(!ok)throw std::runtime_error("check "+std::to_string(checks));};
 try{
 check(parse("ok").valid);check(parse(" \nok\r\n").messages.empty());check(!parse("okay").valid);
 check(!parse("error {callsign already in use}").accepted);
 auto r=parse("ok {EGLL cpdlc {/data2/1//NE/CLIMB@FL350}} {AOXDSP telex {WX {DETAIL} NOW}}");
 check(r.valid&&r.messages.size()==2);check(r.messages[0].type=="cpdlc");check(r.messages[0].packet=="/data2/1//NE/CLIMB@FL350");
 check(r.messages[1].packet=="WX {DETAIL} NOW");
 for(auto s:{"ok {A telex {x}","ok {A telex {x}}garbage","ok { telex {x}}","ok {A {x}}","ok {A telex x}","ok {A telex {x}} {broken}"})check(!parse(s).valid);
 check(!parse(std::string(65537,'x')).valid);check(formEncode("A&B +@/\r\n")=="A%26B%20%2B%40%2F%0D%0A");
 check(!parse(std::string("ok {A telex {x\0y}}",18)).valid);
 Queue q;check(!q.enqueue("A","B","poll","x"));check(!q.enqueue("A","B","cpdlc",std::string(4097,'x')));
 check(!q.enqueue("A","B","telex",std::string("x\0y",3)));check(!q.enqueue("A&B","B","telex","x"));
 check(q.enqueue("A","B","cpdlc","/data2/1//NE/TEST"));auto id=q.front()->id;check(!q.begin(id+1));check(q.begin(id));
 check(q.finish(id,Delivery::Uncertain));check(!q.retryDefinite());check(!q.begin(id));check(q.size()==1);
 Queue retry;check(retry.enqueue("A","B","telex","x"));id=retry.front()->id;check(retry.begin(id));check(retry.finish(id,Delivery::NotSubmitted));check(retry.retryDefinite());check(retry.begin(id));check(retry.finish(id,Delivery::Accepted));check(retry.size()==0);
 Queue full;for(unsigned n=0;n<Queue::Capacity;++n)check(full.enqueue("A","B","telex","x"));check(!full.enqueue("A","B","telex","overflow"));check(full.size()==Queue::Capacity);
 const Time now{};PollSchedule s;check(!s.due(now+std::chrono::hours(24)));s.firstOutboundAccepted(now);check(!s.due(now+std::chrono::seconds(19)));check(s.due(now+std::chrono::seconds(20)));
 s.completed(now,0);check(!s.due(now+std::chrono::seconds(44)));check(s.due(now+std::chrono::seconds(45)));s.completed(now,30);check(!s.due(now+std::chrono::seconds(74)));check(s.due(now+std::chrono::seconds(75)));
 s.expedite(now);check(!s.due(now+std::chrono::seconds(19)));check(s.due(now+std::chrono::seconds(20)));s.completed(now,0);s.expedite(now+std::chrono::seconds(40));check(s.due(now+std::chrono::seconds(45)));
 std::cout<<"CORE_CHECKS="<<checks<<" PASS\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
