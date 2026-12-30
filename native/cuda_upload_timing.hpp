#pragma once
#include <cstddef>

namespace sw {
struct CudaUploadTiming {
    double copyMs=0, waitMs=0, mapMs=0, unmapMs=0;
    std::size_t frames=0, bytes=0;
};
}
