// HOTD2 add-on: the members that need neither HOTD1's data nor the PC port: one function a member, each in its own
// <name>_member.cpp. `root`: the member's folder; `notes`: what the cartridge cannot give, in plain words.
#pragma once

#include "addon/hotd2/import.h"

#include <filesystem>
#include <string>
#include <vector>

namespace hotd::hotd2 {

using MemberFn = BuildResult (*)(const Cart& cart, const std::filesystem::path& root, const Progress& progress,
                                 std::vector<std::string>& notes, std::string& err);

BuildResult itemsMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult rankingMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult gunFlashMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult bloodSprayMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult bloodPoolMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult crosshairMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult nameEntryMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult gunSoundsMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult systemSoundsMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult creatureVoicesMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult civVoicesMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult gameOverMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);   // (hud_member.cpp)
BuildResult hudMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult titleMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult subtitleFontMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
// one model of an effect as HOTD2 blends it (solid, added or see-through, its own alpha), z mirrored into HOTD1's space; bend: a
// book's leaf as it turns, 0 flat .. 1 upright
bool writeEffectGlb(class CartFiles& files, const struct FilePart& at, const std::filesystem::path& path, std::string& err,
                    double bend = 0);

// his picture loops (the veins and worms, 40 frames) for his own rig (rig/boss5.glb, characters-hotd2): the files in
// root/parts/magician, `lines`: its [character]'s attach lines. Each file in its node's own space
bool magicianRigLoops(class CharacterBuilder& builder, const std::filesystem::path& root, std::string& lines, std::string& err);
BuildResult magicianMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);
BuildResult samsonStrengthMember(const Cart&, const std::filesystem::path&, const Progress&, std::vector<std::string>&, std::string&);

} // namespace hotd::hotd2
