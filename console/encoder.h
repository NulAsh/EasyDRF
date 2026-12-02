#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace tx {
enum class Compression { automatic, none, lzma };
enum class Format { wav, flac };

struct Options {
    std::vector<std::filesystem::path> inputs;
    std::filesystem::path output;
    std::string name;
    std::string callsign = "Call";
    char mode = 'B';
    int qam = 16;
    int bandwidth = 2500;
    bool longInterleave = false;
    bool lowProtection = false;
    int leadFrames = 24;
    int copies = 1;
    int rs = 0;
    double offset = 350;
    double levelDb = -3;
    Compression compression = Compression::automatic;
    Format format = Format::wav;
    int channels = 2;
    int flacLevel = 5;
};

struct Payload {
    std::string name;
    std::vector<unsigned char> bytes;
};

Payload loadFile(const std::filesystem::path& path, const Options& options);
std::uint64_t encode(const Options& options);
}
