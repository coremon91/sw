#pragma once
#include "core.hpp"
#include "cuda_upload_timing.hpp"
namespace sw {
struct Image { int width=0,height=0; std::vector<uint8_t> rgba; };
struct GpuStages { double upload=0,compose=0,download=0,monitor=0; CudaUploadTiming cudaUpload; };
struct GpuResult { GpuStages stages; std::array<FramePtr,2> output; std::array<Image,6> monitors; RenderState outputState; };
class GpuCompositor {
public:
    GpuCompositor();
    ~GpuCompositor();
    void initialize(Format,bool pipelined=false);
    GpuResult render(const std::array<FramePtr,4>&,const RenderState&,uint64_t tick,bool monitors,bool produceOutputs=true,unsigned outputMask=3);
    std::string adapter() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
