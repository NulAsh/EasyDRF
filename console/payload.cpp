#include "encoder.h"
#include "common/RS/RS-coder.h"
#include <algorithm>
#include <fstream>
#include <lzma.h>
#include <stdexcept>

namespace tx {
using Bytes = std::vector<unsigned char>;

static bool autoCompress(const std::string& name)
{
    auto ext = std::filesystem::u8path(name).extension().u8string();
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    const char* extensions[] = {".html", ".htm", ".css", ".js", ".xml", ".json", ".ico", ".svg", ".mid", ".txt"};
    return std::find(std::begin(extensions), std::end(extensions), ext) != std::end(extensions);
}

static Bytes compress(const Bytes& source)
{
    lzma_options_lzma opt{};
    if (lzma_lzma_preset(&opt, 9)) throw std::runtime_error("LZMA preset unavailable");
    opt.dict_size = 1u << 25;
    opt.nice_len = 255;
    lzma_filter filters[] = {{LZMA_FILTER_LZMA1, &opt}, {LZMA_VLI_UNKNOWN, nullptr}};
    // EasyDRF uses five LZMA properties followed by a 24-bit original length.
    Bytes data(8 + lzma_stream_buffer_bound(source.size()));
    if (lzma_properties_encode(filters, data.data()) != LZMA_OK) throw std::runtime_error("Invalid LZMA properties");
    for (int i = 0; i < 3; ++i) data[5+i] = static_cast<unsigned char>(source.size() >> (i*8));
    size_t pos = 8;
    unsigned char empty = 0;
    if (lzma_raw_buffer_encode(filters, nullptr, source.empty() ? &empty : source.data(), source.size(),
                               data.data(), &pos, data.size()) != LZMA_OK)
        throw std::runtime_error("LZMA compression failed");
    data.resize(pos);
    return data;
}

static Bytes protect(const Bytes& data, const std::string& name, size_t originalSize, int level)
{
    const std::string marker = "EasyDRFHeader/|";
    Bytes input(marker.begin(), marker.end());
    const size_t headerSize = 21 + name.size();
    input.push_back(2);
    input.push_back(static_cast<unsigned char>(headerSize));
    input.push_back(static_cast<unsigned char>(headerSize >> 8));
    for (int i = 0; i < 3; ++i) input.push_back(static_cast<unsigned char>(originalSize >> (i*8)));
    input.insert(input.end(), name.begin(), name.end());
    input.insert(input.end(), data.begin(), data.end());
    const unsigned sizes[] = {224, 192, 160, 128};
    const unsigned k = sizes[level-1];
    Bytes encoded(255 * ((input.size() + k-1) / k));
    decltype(&rs1encode) encoders[] = {rs1encode, rs2encode, rs3encode, rs4encode};
    if (encoders[level-1](input.data(), encoded.data(), static_cast<unsigned>(input.size())))
        throw std::runtime_error("Reed-Solomon encoding failed");
    Bytes result(encoded.size());
    distribute(encoded.data(), result.data(), static_cast<unsigned>(encoded.size()), false);
    return result;
}

Payload loadFile(const std::filesystem::path& path, const Options& opt)
{
    if (!std::filesystem::is_regular_file(path)) throw std::runtime_error("Input is not a regular file: " + path.u8string());
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("Cannot open input " + path.u8string());
    auto size = in.tellg();
    if (size < 0 || size > 524288) throw std::runtime_error("Input must be a file of at most 512 KiB: " + path.u8string());
    in.seekg(0);
    Bytes data(static_cast<size_t>(size));
    if (!data.empty() && !in.read(reinterpret_cast<char*>(data.data()), data.size()))
        throw std::runtime_error("Cannot read input " + path.u8string());
    std::string name = opt.name.empty() ? path.filename().u8string() : opt.name;
    if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != name.npos ||
        std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; }))
        throw std::runtime_error("Invalid transmitted filename: " + name);
    if (opt.compression == Compression::lzma || (opt.compression == Compression::automatic && autoCompress(name))) {
        data = compress(data);
        name += ".lz";
    }
    if (name.size() > 80) throw std::runtime_error("Transmitted filename exceeds 80 bytes: " + name);
    if (opt.rs) data = protect(data, name, static_cast<size_t>(size), opt.rs);
    return {std::move(name), std::move(data)};
}
}
