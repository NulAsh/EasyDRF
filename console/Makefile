# GNU make, a C++17 compiler and pkg-config. Run make -C console.
CXX ?= c++
PKG_CONFIG ?= pkg-config
PACKAGES := fftw3 flac liblzma
CPPFLAGS += -DEASYDRF_FILE_ENCODER -I.. $(shell $(PKG_CONFIG) --cflags $(PACKAGES))
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -MMD -MP
BUILD ?= build
PROGRAM := $(BUILD)/easydrf-encode
ifeq ($(OS),Windows_NT)
PROGRAM := $(PROGRAM).exe
LDFLAGS += -municode
endif
ifeq ($(STATIC),1)
CPPFLAGS += -DFLAC__NO_DLL -DLZMA_API_STATIC
LDFLAGS += -static
LDLIBS += $(shell $(PKG_CONFIG) --static --libs $(PACKAGES))
else
LDLIBS += $(shell $(PKG_CONFIG) --libs $(PACKAGES))
endif

SHARED := CRC Parameter OFDM DRMSignalIO fir FAC/FAC RS/RS-coder \
          datadecoding/DataDecoder datadecoding/DABMOT datadecoding/MOTSlideShow \
          interleaver/BlockInterleaver interleaver/SymbolInterleaver \
          matlib/MatlibStdToolbox matlib/MatlibSigProToolbox \
          mlc/MLC mlc/ConvEncoder mlc/ChannelCode mlc/BitInterleaver \
          mlc/QAMMapping mlc/EnergyDispersal \
          ofdmcellmapping/CellMappingTable ofdmcellmapping/OFDMCellMapping
OBJECTS := $(addprefix $(BUILD)/common/,$(addsuffix .o,$(SHARED))) \
           $(addprefix $(BUILD)/,main.o encoder.o audio.o payload.o inverse_fft.o)

.PHONY: all clean
all: $(PROGRAM)
$(PROGRAM): $(OBJECTS)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@
$(BUILD)/common/%.o: ../common/%.cpp
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(BUILD)/%.o: %.cpp
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
clean:
	$(RM) -r "$(BUILD)"
-include $(OBJECTS:.o=.d)
