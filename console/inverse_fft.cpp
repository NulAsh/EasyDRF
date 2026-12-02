#include "common/matlib/MatlibStdToolbox.h"
#include <stdexcept>

CFftPlans::~CFftPlans()
{
    if (inverse) fftw_destroy_plan(inverse);
    fftw_free(input);
    fftw_free(output);
}

void CFftPlans::Init(int size)
{
    if (inverse) fftw_destroy_plan(inverse);
    inverse = nullptr;
    fftw_free(input);
    fftw_free(output);
    input = fftw_alloc_complex(size);
    output = fftw_alloc_complex(size);
    if (!input || !output) throw std::bad_alloc();
    inverse = fftw_plan_dft_1d(size, input, output, FFTW_BACKWARD, FFTW_ESTIMATE);
    if (!inverse) throw std::runtime_error("Could not initialize the OFDM inverse FFT");
}

CComplexVector Ifft(CComplexVector& bins, const CFftPlans& plan)
{
    const int size = bins.GetSize();
    for (int i = 0; i < size; ++i) {
        plan.input[i][0] = bins[i].real();
        plan.input[i][1] = bins[i].imag();
    }
    fftw_execute(plan.inverse);
    CComplexVector result(size, VTY_TEMP);
    const double scale = 1.0 / size;
    for (int i = 0; i < size; ++i)
        result[i] = CComplex(plan.output[i][0] * scale, plan.output[i][1] * scale);
    return result;
}
