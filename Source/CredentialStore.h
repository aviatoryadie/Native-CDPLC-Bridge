#pragma once
#include "Settings.h"
namespace nativebridge {
inline bool saveCredential(const std::filesystem::path& root,const std::string& secret){
 auto loaded=loadSettings(root);if(!loaded.ok)return false;loaded.settings.code=secret;return saveSettings(root,loaded.settings);
}
inline std::optional<std::string> loadCredential(const std::filesystem::path& root){
 auto loaded=loadSettings(root);if(!loaded.ok||loaded.settings.code.empty())return {};return loaded.settings.code;
}
}
