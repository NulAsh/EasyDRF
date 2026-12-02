#include "encoder.h"
#include "common/GlobalDefinitions.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
constexpr char help[] = R"(Usage: easydrf-encode [options] -o OUTPUT INPUT [INPUT ...]

Write a 48 kHz, 16-bit EasyDRF cassette recording. Files are sent in argument order.
  -o, --output PATH             Destination file (required)
  --format wav|flac             Default: infer from output extension
  --mode A|B|E                  Robustness mode (B)
  --qam 4|16|64                 MSC constellation (16)
  --bandwidth 2300|2500         Channel bandwidth in Hz (2500)
  --interleave short|long       Time interleaving, 0.4 or 2 seconds (short)
  --protection normal|low       MSC error protection (normal)
  --rs 0..4                     Additional Reed-Solomon protection (0 = off)
  --copies 1..3                 Consecutive transmissions of each file (1)
  --lead-in short|long|FRAMES   Acquisition time in 0.4 s frames (long = 24, short = 14)
  --offset HZ                   Lower carrier offset in Hz (350)
  --level-db DB                 Output level from -96 to -3 dB (-3)
  --callsign TEXT               FAC station label, up to 9 printable ASCII characters (Call)
  --compression auto|none|lzma  Input-file compression (auto, selected by extension)
  --name NAME                   Transmitted filename when encoding a single input
  --channels 1|2                Mono or identical stereo channels (2)
  --flac-level 0..8             FLAC compression effort (5)
  --                            End option parsing
  -h, --help                    Show this help
)";
struct Usage : std::runtime_error { using std::runtime_error::runtime_error; };

int integer(const std::string& key, const std::string& val, int lo, int hi)
{
    int n;
    auto part = std::from_chars(val.data(), val.data()+val.size(), n);
    if (part.ec != std::errc() || part.ptr != val.data()+val.size() || n < lo || n > hi)
        throw Usage("Invalid value for " + key + ": " + val);
    return n;
}

double number(const std::string& key, const std::string& val)
{
    size_t end = 0;
    try {
        auto n = std::stod(val, &end);
        if (end == val.size() && std::isfinite(n)) return n;
    } catch (const std::exception&) {}
    throw Usage("Invalid value for " + key + ": " + val);
}

int run(const std::vector<std::string>& args)
{
    tx::Options opt;
    bool positional = false;
    std::string format;
    for (size_t i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (positional || arg.empty() || arg[0] != '-') {
            opt.inputs.push_back(std::filesystem::u8path(arg));
            continue;
        }
        if (arg == "--") { positional = true; continue; }
        if (arg == "--help" || arg == "-h") { std::cout << help; return 0; }
        const auto equals = arg.find('=');
        auto key = arg.substr(0, equals);
        if (equals == arg.npos && i+1 == args.size()) throw Usage("Missing value for " + key);
        auto val = equals == arg.npos ? args[++i] : arg.substr(equals+1);
        if (key == "-o" || key == "--output") opt.output = std::filesystem::u8path(val);
        else if (key == "--format") format = val;
        else if (key == "--mode" && (val == "A" || val == "B" || val == "E")) opt.mode = val[0];
        else if (key == "--qam" && (val == "4" || val == "16" || val == "64")) opt.qam = std::stoi(val);
        else if (key == "--bandwidth" && (val == "2300" || val == "2500")) opt.bandwidth = std::stoi(val);
        else if (key == "--interleave" && (val == "short" || val == "long")) opt.longInterleave = val == "long";
        else if (key == "--protection" && (val == "normal" || val == "low")) opt.lowProtection = val == "low";
        else if (key == "--rs") opt.rs = integer(key, val, 0, 4);
        else if (key == "--copies") opt.copies = integer(key, val, 1, 3);
        else if (key == "--lead-in") {
            if (val == "short") opt.leadFrames = 14;
            else if (val == "long") opt.leadFrames = 24;
            else opt.leadFrames = integer(key, val, 0, 1000000);
        }
        else if (key == "--offset") opt.offset = number(key, val);
        else if (key == "--level-db") opt.levelDb = number(key, val);
        else if (key == "--callsign") opt.callsign = val;
        else if (key == "--name" && !val.empty()) opt.name = val;
        else if (key == "--channels") opt.channels = integer(key, val, 1, 2);
        else if (key == "--flac-level") opt.flacLevel = integer(key, val, 0, 8);
        else if (key == "--compression" && (val == "auto" || val == "none" || val == "lzma"))
            opt.compression = val == "auto" ? tx::Compression::automatic :
                              val == "lzma" ? tx::Compression::lzma : tx::Compression::none;
        else throw Usage("Unknown option or unsupported value: " + key + " " + val);
    }
    if (opt.inputs.empty() || opt.output.empty()) throw Usage("Supply at least one input and -o OUTPUT");
    if (!opt.name.empty() && opt.inputs.size() != 1) throw Usage("--name requires exactly one input");
    if (opt.offset < 0 || opt.offset + opt.bandwidth > 6000) throw Usage("Channel must fit inside the modem's 0..6000 Hz passband");
    if (opt.levelDb < -96 || opt.levelDb > -3) throw Usage("--level-db must be between -96 and -3");
    if (opt.callsign.size() > 9 || !std::all_of(opt.callsign.begin(), opt.callsign.end(),
        [](unsigned char c) {return c >= 32 && c <= 126;})) throw Usage("Invalid --callsign (use up to 9 printable ASCII characters)");
    if (format.empty()) {
        format = opt.output.extension().u8string();
        if (!format.empty()) format.erase(0, 1);
        for (char& c : format) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    if (format == "wav") opt.format = tx::Format::wav;
    else if (format == "flac") opt.format = tx::Format::flac;
    else throw Usage("Use a .wav or .flac output extension, or specify --format wav|flac");
    auto frames = tx::encode(opt);
    std::cout << opt.output.u8string() << " (" << frames << " samples/channel, " << frames/48000.0 << " s)\n";
    return 0;
}
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
    try {
        std::vector<std::string> args;
        for (int i = 1; i < argc; ++i) args.push_back(std::filesystem::path(argv[i]).u8string());
        return run(args);
    } catch (const Usage& e) {
        std::cerr << "easydrf-encode: " << e.what() << "\nSee --help for usage.\n";
        return 2;
    } catch (const CGenErr& e) {
        std::cerr << "easydrf-encode: " << e.strError << '\n';
    } catch (const std::exception& e) {
        std::cerr << "easydrf-encode: " << e.what() << '\n';
    }
    return 1;
}
