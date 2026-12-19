#pragma once
#include "Provider.h"
#include <optional>
// Follow the ACARS network selected in AeroOpsX (AOX).
//
// Contract (published by AOX, read-only for everyone else):
//   DataRef  AeroOpsX/acars/network_profile   xplmType_Int, read-only
//   0 = no network selected yet (or AOX preferences not loaded)
//   1 = Hoppie: VATSIM   2 = Hoppie: IVAO   3 = Hoppie: Independent
//   4 = SayIntentions.AI
//   Any other value is reserved and ignored.
// The numbers are AOX's own ACARS network profile ids. All three Hoppie
// networks share the Hoppie server and logon, so they map to the bridge's
// Hoppie service; only SayIntentions selects the SayIntentions service.
namespace nativebridge::aox {
inline constexpr char NetworkDataRef[]="AeroOpsX/acars/network_profile";
inline constexpr int ProfileNone=0,ProfileVatsim=1,ProfileIvao=2,ProfileIndependent=3,ProfileSayIntentions=4;
inline std::optional<Provider> providerFor(int profile){
 if(profile>=ProfileVatsim&&profile<=ProfileIndependent)return Provider::Hoppie;
 if(profile==ProfileSayIntentions)return Provider::SayIntentions;
 return std::nullopt;
}
inline const char* networkName(int profile){
 switch(profile){case ProfileVatsim:return "Hoppie: VATSIM";case ProfileIvao:return "Hoppie: IVAO";case ProfileIndependent:return "Hoppie: Independent";case ProfileSayIntentions:return "SayIntentions.AI";default:return "";}
}
// Decides when the bridge should switch its Service to match AOX.
// One switch is attempted per AOX selection; if it fails (for example the
// settings could not be saved) it is not retried until AOX changes network,
// following is turned back on, or AOX disappears and returns.
class Follower {
 int profile_=-1;bool failed_=false;
public:
 // follow: the user's "Follow AOX network" setting. detected: the AOX DataRef exists.
 // canApply: settings are writable and the user is not editing a key right now.
 std::optional<Provider> want(bool follow,bool detected,int profile,Provider current,bool canApply){
  if(!follow||!detected){profile_=-1;failed_=false;return std::nullopt;}
  auto target=providerFor(profile);if(!target)return std::nullopt;
  if(profile!=profile_){profile_=profile;failed_=false;}
  if(*target==current||failed_||!canApply)return std::nullopt;
  return target;
 }
 void failed(){failed_=true;}
};
// True when the bridge is actively following a valid AOX selection.
inline bool following(bool follow,bool detected,int profile){return follow&&detected&&providerFor(profile).has_value();}
}
