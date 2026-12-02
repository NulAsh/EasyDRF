#include "audio.h"
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
namespace tx {
AudioFile::Staging::Staging(const fs::path& target)
{
    std::random_device random;
    for (int i = 0; i < 32; ++i) {
        auto candidate = target.parent_path() / (".easydrf-" + std::to_string(random()));
        if (fs::create_directory(candidate)) {
            directory = candidate;
            return;
        }
    }
    throw std::runtime_error("Could not create a temporary output beside " + target.u8string());
}

AudioFile::Staging::~Staging()
{
    std::error_code ignored;
    fs::remove(directory / "audio", ignored);
    fs::remove(directory, ignored);
}

static FLAC__StreamEncoderWriteStatus writeFlac(const FLAC__StreamEncoder*, const FLAC__byte data[],
    size_t size, unsigned, unsigned, void* context)
{
    auto& out = *static_cast<std::ofstream*>(context);
    out.write(reinterpret_cast<const char*>(data), size);
    return out ? FLAC__STREAM_ENCODER_WRITE_STATUS_OK : FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;
}

static FLAC__StreamEncoderSeekStatus seekFlac(const FLAC__StreamEncoder*, FLAC__uint64 off, void* context)
{
    auto& out = *static_cast<std::ofstream*>(context);
    out.seekp(static_cast<std::streamoff>(off));
    return out ? FLAC__STREAM_ENCODER_SEEK_STATUS_OK : FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;
}

static FLAC__StreamEncoderTellStatus tellFlac(const FLAC__StreamEncoder*, FLAC__uint64* off, void* context)
{
    auto pos = static_cast<std::ofstream*>(context)->tellp();
    if (pos < 0) return FLAC__STREAM_ENCODER_TELL_STATUS_ERROR;
    *off = static_cast<FLAC__uint64>(pos);
    return FLAC__STREAM_ENCODER_TELL_STATUS_OK;
}

AudioFile::AudioFile(const Options& opt)
    : target(opt.output), staging(target), output(staging.directory / "audio", std::ios::binary),
      flac(nullptr, FLAC__stream_encoder_delete), channels(opt.channels)
{
    if (!output) throw std::runtime_error("Could not open the temporary audio file");
    if (opt.format == Format::wav) {
        wavHeader(0);
        return;
    }
    flac.reset(FLAC__stream_encoder_new());
    if (!flac) throw std::bad_alloc();
    FLAC__stream_encoder_set_compression_level(flac.get(), opt.flacLevel);
    FLAC__stream_encoder_set_channels(flac.get(), channels);
    FLAC__stream_encoder_set_bits_per_sample(flac.get(), 16);
    FLAC__stream_encoder_set_sample_rate(flac.get(), 48000);
    auto status = FLAC__stream_encoder_init_stream(flac.get(), writeFlac, seekFlac, tellFlac, nullptr, &output);
    if (status != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
        throw std::runtime_error(FLAC__StreamEncoderInitStatusString[status]);
}

AudioFile::~AudioFile() = default;

void AudioFile::wavHeader(std::uint32_t size)
{
    auto little = [this](std::uint32_t value, int count) {
        for (int i = 0; i < count; ++i) {
            output.put(static_cast<char>(value & 255));
            value >>= 8;
        }
    };
    output.write("RIFF", 4);
    little(36 + size, 4);
    output.write("WAVEfmt ", 8);
    little(16, 4);
    little(1, 2);
    little(channels, 2);
    little(48000, 4);
    little(48000 * channels * 2, 4);
    little(channels * 2, 2);
    little(16, 2);
    output.write("data", 4);
    little(size, 4);
}

void AudioFile::write(const short* stereo, std::size_t frames)
{
    if (flac) {
        flacBuffer.resize(frames * channels);
        for (size_t i = 0; i < flacBuffer.size(); ++i) flacBuffer[i] = stereo[(i / channels) * 2];
        if (!FLAC__stream_encoder_process_interleaved(flac.get(), flacBuffer.data(), static_cast<unsigned>(frames)))
            throw std::runtime_error(FLAC__stream_encoder_get_resolved_state_string(flac.get()));
    } else {
        if ((samples + frames) * channels * 2 > UINT32_MAX - 36)
            throw std::runtime_error("Recording exceeds the RIFF WAV size limit. Use --format flac or split the inputs.");
        wavBuffer.resize(frames * channels * 2);
        for (size_t i = 0; i < frames * channels; ++i) {
            const auto s = static_cast<std::uint16_t>(stereo[(i / channels) * 2]);
            wavBuffer[i * 2] = static_cast<unsigned char>(s);
            wavBuffer[i * 2 + 1] = static_cast<unsigned char>(s >> 8);
        }
        output.write(reinterpret_cast<const char*>(wavBuffer.data()), wavBuffer.size());
        if (!output) throw std::runtime_error("Writing WAV samples failed");
    }
    samples += frames;
}

std::uint64_t AudioFile::finish()
{
    if (flac) {
        if (!FLAC__stream_encoder_finish(flac.get())) throw std::runtime_error("Finalizing FLAC failed");
        flac.reset();
    } else {
        output.seekp(0);
        wavHeader(static_cast<std::uint32_t>(samples * channels * 2));
    }
    output.close();
    if (!output) throw std::runtime_error("Closing the output file failed");
    fs::rename(staging.directory / "audio", target);
    return samples;
}
}
