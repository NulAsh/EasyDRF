#pragma once
#include "encoder.h"
#include <FLAC/stream_encoder.h>
#include <fstream>
#include <memory>

namespace tx {
class AudioFile {
public:
    explicit AudioFile(const Options& options);
    ~AudioFile();
    // The shared transmitter emits identical left and right 48 kHz samples.
    void write(const short* stereo, std::size_t frames);
    std::uint64_t finish();

private:
    struct Staging {
        explicit Staging(const std::filesystem::path& target);
        ~Staging();
        std::filesystem::path directory;
    };
    std::filesystem::path target;
    Staging staging;
    std::ofstream output;
    std::unique_ptr<FLAC__StreamEncoder, decltype(&FLAC__stream_encoder_delete)> flac;
    int channels;
    std::uint64_t samples = 0;
    std::vector<FLAC__int32> flacBuffer;
    std::vector<unsigned char> wavBuffer;
    void wavHeader(std::uint32_t size);
};
}
