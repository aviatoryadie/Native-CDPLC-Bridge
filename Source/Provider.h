#pragma once
#include <string>
#include <filesystem>
namespace nativebridge {
enum class Provider {Hoppie=0,SayIntentions=1};
inline bool validProvider(Provider p){return p==Provider::Hoppie||p==Provider::SayIntentions;}
inline const char* providerId(Provider p){return p==Provider::SayIntentions?"sayintentions":"hoppie";}
inline const char* providerName(Provider p){return p==Provider::SayIntentions?"SayIntentions.AI":"Hoppie";}
inline const wchar_t* providerHost(Provider p){return p==Provider::SayIntentions?L"acars.sayintentions.ai":L"www.hoppie.nl";}
inline const char* providerEndpoint(Provider p){return p==Provider::SayIntentions?"https://acars.sayintentions.ai/acars/system/connect.html":"https://www.hoppie.nl/acars/system/connect.html";}
inline std::filesystem::path providerStore(const std::filesystem::path& root,Provider p){return p==Provider::SayIntentions?root/L"SayIntentions":root;}
}
