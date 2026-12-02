#include "encoder.h"
#include "audio.h"
#include "common/DRMSignalIO.h"
#include "common/FAC/FAC.h"
#include "common/OFDM.h"
#include "common/datadecoding/DataDecoder.h"
#include "common/interleaver/SymbolInterleaver.h"
#include "common/mlc/MLC.h"
#include "common/ofdmcellmapping/OFDMCellMapping.h"
#include <set>
#include <stdexcept>

namespace tx {
static void configure(CParameter& p, const Options& opt)
{
    p.ResetServicesStreams();
    p.iFrameIDTransm = 0;
    p.iNumDecodedBitsMSC = 0;
    p.iNumBitsHierarchFrameTotal = 0;
    const auto mode = opt.mode == 'A' ? RM_ROBUSTNESS_MODE_A :
                      opt.mode == 'B' ? RM_ROBUSTNESS_MODE_B : RM_ROBUSTNESS_MODE_E;
    p.InitCellMapTable(mode, opt.bandwidth == 2300 ? SO_0 : SO_1);
    p.MSCPrLe.iPartB = opt.lowProtection ? 1 : 0;
    p.eMSCCodingScheme = opt.qam == 4 ? CParameter::CS_1_SM :
                         opt.qam == 16 ? CParameter::CS_2_SM : CParameter::CS_3_SM;
    p.eSymbolInterlMode = opt.longInterleave ? CParameter::SI_LONG : CParameter::SI_SHORT;
    p.iNumAudioService = 0;
    p.iNumDataService = 1;
    auto& service = p.Service[0];
    service.eAudDataFlag = CParameter::SF_DATA;
    service.DataParam.iStreamID = 0;
    service.DataParam.eDataUnitInd = CParameter::DU_DATA_UNITS;
    service.DataParam.eAppDomain = CParameter::AD_DAB_SPEC_APP;
    service.iServiceID = 73;
    service.iServiceDescr = 0;
    service.iLanguage = 7;
    service.strLabel = opt.callsign;
}

std::uint64_t encode(const Options& opt)
{
    CParameter param;
    configure(param, opt);
    CSingleBuffer<_BINARY> dataBits, facBits;
    CSingleBuffer<_COMPLEX> mscCells, mapped, modulated;
    CCyclicBuffer<_COMPLEX> interleaved, facCells;
    CDataEncoder data;
    CMSCMLCEncoder msc;
    CSymbInterleaver interleaver;
    CFACTransmit fac;
    CFACMLCEncoder facMlc;
    COFDMCellMapping mapper;
    COFDMModulation ofdm;

    mapper.Init(param, mapped);
    msc.Init(param, mscCells);
    interleaver.Init(param, interleaved);
    fac.Init(param);
    facBits.Init(NUM_FAC_BITS_PER_BLOCK);
    facMlc.Init(param, facCells);
    ofdm.SetCarOffset(opt.offset);
    ofdm.Init(param, modulated);

    const int bits = param.iNumDecodedBitsMSC;
    param.Service[0].DataParam.iPacketLen = bits / 8 - 3;
    dataBits.Init(bits);
    data.Init(param, true);
    auto* slides = data.GetSliShowEnc();
    int modeHash = opt.mode + (opt.bandwidth == 2300 ? 3 : 5) * 4 + opt.qam * 16 + opt.rs * 32;
    slides->SetProtection(opt.rs, modeHash);
    CVector<short> segments;
    std::set<std::string> names;
    for (const auto& input : opt.inputs) {
        if (std::filesystem::exists(opt.output) && std::filesystem::equivalent(input, opt.output))
            throw std::runtime_error("Output is also an input: " + input.u8string());
        auto payload = loadFile(input, opt);
        const size_t segmentSize = param.Service[0].DataParam.iPacketLen - 11;
        if (payload.bytes.size() > 32768 * segmentSize)
            throw std::runtime_error("File exceeds the 15-bit MOT segment limit for this mode: " + input.u8string());
        if (!names.insert(payload.name).second)
            throw std::runtime_error("Duplicate transmitted filename: " + payload.name);
        for (int copy = 0; copy < opt.copies; ++copy)
            slides->AddFileData(input.u8string(), payload.name, payload.bytes.data(), payload.bytes.size(), segments);
    }

    AudioFile audio(opt);
    CTransmitData pcm([&audio](const CVector<short>& v) { audio.write(v.data(), v.Size()/2); },
                      std::pow(10., (opt.levelDb + 3.)/20.));
    pcm.SetCarOffset(opt.offset);
    pcm.Init(param);
    int frame = 0;
    int lastPayload = 0;
    const int depth = opt.longInterleave ? D_LENGTH_LONG_INTERL : D_LENGTH_SHORT_INTERL;
    do {
        if (dataBits.GetRequestFlag()) {
            ++frame;
            bool done = data.GenerateFrame(*dataBits.QueryWriteBuffer(), bits, frame <= opt.leadFrames, true);
            if (done && !lastPayload) lastPayload = frame;
            dataBits.Put(bits);
            dataBits.SetRequestFlag(false);
        }
        msc.ProcessData(param, dataBits, mscCells);
        interleaver.ProcessData(param, mscCells, interleaved);
        if (facBits.GetRequestFlag()) {
            fac.FACParam(facBits.QueryWriteBuffer(), param);
            facBits.Put(NUM_FAC_BITS_PER_BLOCK);
            facBits.SetRequestFlag(false);
        }
        facMlc.ProcessData(param, facBits, facCells);
        mapper.ProcessData(param, interleaved, facCells, mapped);
        ofdm.ProcessData(param, mapped, modulated);
        pcm.WriteData(param, modulated);
    } while (!lastPayload || pcm.GetFramesWritten() < lastPayload + depth - 1 + NUM_FRAMES_IN_SUPERFRAME);
    return audio.finish();
}
}
