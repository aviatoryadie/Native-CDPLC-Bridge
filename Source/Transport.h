#pragma once
#include "BridgeCore.h"
#include <atomic>
#include <filesystem>
namespace nativebridge {
struct TransportResult {Delivery delivery=Delivery::NotSubmitted;std::string response;std::string reason;};
class Transport {
public:
 virtual ~Transport()=default;
 virtual bool prepare(const std::filesystem::path&){return true;}
 virtual TransportResult exchange(const Outbound&,const std::atomic_bool& stopping)=0;
};
}
