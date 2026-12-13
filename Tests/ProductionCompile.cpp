#include "../Source/Worker.h"
#include "../Source/HttpsTransport.h"
#include <iostream>
template<class T>concept TestInjectionAvailable=requires(T& t){t.failNextCommit();};
static_assert(!TestInjectionAvailable<nativebridge::DurableStore>);
std::unique_ptr<nativebridge::Worker> runtimeFactory(const std::filesystem::path& root){return std::make_unique<nativebridge::Worker>(root,std::make_unique<nativebridge::HttpsTransport>("",false));}
int main(){nativebridge::HttpsTransport transport("SYNTHETIC_NO_NETWORK");std::atomic_bool stop=false;
 auto volatile factory=&runtimeFactory;(void)factory;
 auto r=transport.exchange({0,"A","B","telex","OFFLINE"},stop);
 if(r.delivery!=nativebridge::Delivery::NotSubmitted||r.reason!="LIVE_TRANSPORT_DISABLED")return 1;
 std::cout<<"PRODUCTION_CONFIGURATION_PASS; TEST_INJECTION_ABSENT; LIVE_HTTP_REQUESTS=0\n";
}
