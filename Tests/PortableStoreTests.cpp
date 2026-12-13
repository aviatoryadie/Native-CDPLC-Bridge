#include "../Source/DurableStore.h"
#include <fstream>
#include <iostream>
#include <source_location>
using namespace nativebridge;
std::string readFile(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int wmain(int argc,wchar_t** argv){unsigned checks=0;auto check=[&](bool ok,std::source_location l=std::source_location::current()){++checks;if(!ok)throw std::runtime_error("portable check "+std::to_string(checks)+" line "+std::to_string(l.line()));};try{
 if(argc!=2)return 2;auto parent=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(parent);auto first=parent/L"original",second=parent/L"copied";std::uint64_t id=0;
 {DurableStore store(first);check(store.healthy());id=store.enqueue("TEST1","ATC","cpdlc","PORTABLE@PLAIN@MESSAGE");check(id!=0);}
 check(readFile(first/L"store.bin").find("PORTABLE@PLAIN@MESSAGE")!=std::string::npos);std::filesystem::create_directory(second);std::filesystem::copy_file(first/L"store.bin",second/L"store.bin");
 {DurableStore store(second);check(store.healthy());check(store.state().jobs.size()==1);check(store.state().jobs[0].packet=="PORTABLE@PLAIN@MESSAGE");check(store.begin(id));check(store.finish(id,Delivery::Accepted,"ok"));check(store.state().jobs.empty());}
 {std::fstream file(first/L"store.bin",std::ios::binary|std::ios::in|std::ios::out);file.seekg(-1,std::ios::end);char byte=0;file.read(&byte,1);byte^=16;file.seekp(-1,std::ios::end);file.write(&byte,1);}
 auto damaged=readFile(first/L"store.bin");{DurableStore store(first);check(!store.healthy());check(store.reason()=="STORE_CHECKSUM_FAILED");}check(readFile(first/L"store.bin")==damaged);
 auto archive=parent/L"archive";
 {DurableStore store(archive);check(store.healthy());id=store.enqueue("TEST1","ATC","cpdlc","UNCERTAIN@DO@NOT@RESEND");check(store.begin(id));check(store.finish(id,Delivery::Uncertain));store.failNextCommit();check(!store.archiveHeld(id));check(!store.healthy());check(std::filesystem::exists(archive/L"History"/(std::to_wstring(id)+L".nhb")));}
 {DurableStore store(archive);check(store.healthy());check(store.state().jobs.size()==1);check(store.state().jobs[0].delivery==Delivery::Uncertain);check(store.archiveHeld(id));check(store.state().jobs.empty());check(!store.archiveHeld(id));}
 {DurableStore store(archive);check(store.healthy());check(store.state().jobs.empty());}
 std::cout<<"PORTABLE_STATE_CHECKS="<<checks<<" PASS; NO_ACCOUNT_BINDING; CHECKSUM_CORRUPTION_AND_ARCHIVE_RECOVERY; LIVE_REQUESTS=0\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
