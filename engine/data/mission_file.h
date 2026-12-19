#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Reader for the mission containers of the Windows CD, FCopLAPD\missions\* (docs/formate.md).
namespace fcop {

struct Resource {
    std::string type;  // four characters in reading order, e.g. "Cobj"
    std::uint32_t number = 0;
    std::vector<std::uint8_t> header;  // the SHDR chunk from its byte 20 on, mostly not understood yet
    std::vector<std::uint8_t> data;
};

// A part of the file named by a SWVR chunk: speech (resources "snds", "canm") or music (MSIC samples).
struct Stream {
    std::string name;
    std::size_t at = 0;  // where its SWVR chunk stands in the file
    std::vector<Resource> resources;
    std::vector<std::uint8_t> samples;  // the MSIC blocks joined: unsigned 8 bit stereo
};

struct MissionFile {
    std::string error;  // empty when every byte of the file was understood
    std::vector<Resource> resources;
    std::vector<Stream> streams;
    std::map<std::string, std::size_t> chunks;  // chunk tag -> count
};

MissionFile parse_mission(const std::uint8_t* bytes, std::size_t size);
MissionFile load_mission(const std::wstring& path);

// The first resource of this type and number, or nullptr. The pair is not unique in every file.
const Resource* find_resource(const std::vector<Resource>& list, const char* type, std::uint32_t number);

}  // namespace fcop
