#ifndef UCDU_BRIDGE_ABI_V1_INCLUDED
#define UCDU_BRIDGE_ABI_V1_INCLUDED
#pragma once
#include <cstdint>
#include <type_traits>
// Optional, provider-neutral XPLM synchronous message ABI. All calls on simulator
// main thread. Provider must copy input; no retained pointers or callbacks.
namespace ucdu_bridge {
constexpr int message=0x55434455;
constexpr std::uint32_t version=1;
enum Operation:std::uint32_t { Probe=0, Acquire, Release, Status, Peek, Ack, Send, Result, Capabilities };
constexpr std::uint64_t capability_telex=1,capability_cpdlc=2;
// Capabilities returns bits in request_id; old ABI-1 providers may reject it.
enum Code:std::uint32_t { Unsupported=0, Ok, Busy, Invalid, Disconnected, Pending, Accepted, Rejected, Unknown };
struct Request {
    std::uint32_t bytes=sizeof(Request),abi=version,operation=Probe,code=Unsupported;
    std::uint64_t session=0,request_id=0,receipt_id=0,cursor=0;
    char callsign[9]{},credential[129]{},to[9]{},type[9]{},body[4097]{};
    char scope[129]{},from[9]{},reason[97]{};
};
static_assert(std::is_standard_layout_v<Request>);
// Acquire is explicit opt-in. Refuse if another controller is active. A lease
// isolates legacy clients; expiry stops transport. Status renews the lease.
// Peek never consumes. Ack names scope/id/cursor after durable client storage.
// Accepted means durable bridge enqueue only, never delivery or ATC acceptance.
// No provider may replay an uncertain request after restart/reconnect.
}

#endif

