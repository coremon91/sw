#pragma once
#include "gpu.hpp"
#include "timing_metrics.hpp"
#include "io.hpp"
#include "media.hpp"
#include <condition_variable>
#include <deque>
#include <thread>
#include <atomic>
namespace sw {
struct Configuration {
    Mode mode=Mode::Hd;
    bool synthetic=true;
    bool receiveOnly=false;
    std::string receiveBackend="decklink";
    std::string mediaPath;
    bool mediaLoop=false;
    std::array<Endpoint,4> inputs;
    std::array<Endpoint,2> outputs;
};
struct FaultSample {
    uint64_t tick=0;
    double wake=0,work=0,late=0,source=0,output=0;
    GpuStages stages;
    std::array<uint64_t,6> drops{};
    std::array<AjaDropContext,6> ajaHardware{},ajaQueue{};
    int64_t utcMs=0;
};
struct Snapshot {
    DeadlineCounts misses;
    TimingMetric upload,compose,download,monitor,output;
    TimingMetric cudaCopy,cudaWait,cudaMap,cudaUnmap;
    uint64_t lostEvents=0;
    MediaStatus media;
    bool running=false, starting=false, synthetic=true;
    bool receiveOnly=false;
    std::array<bool,4> assigned{};
    std::array<bool,2> outputAssigned{};
    std::array<double,4> inputFps{};
    std::array<uint64_t,4> monitorSkipped{};
    std::array<uint32_t,4> audioBuffered{};
    std::array<double,2> outputAudioPeak{-120.,-120.};
    bool muted=true;
    uint64_t audioOverflowFrames=0;
    RenderState state;
    std::array<Image,6> monitors;
    std::array<bool,4> signal{};
    std::array<IoStats,6> io;
    uint64_t ticks=0, overruns=0, audioUnderruns=0;
    uint64_t monitorFrames=0;
    double monitorFps=0;
    double renderMs=0, sourceMs=0, gpuMs=0;
    TimingMetric wakeTiming,renderTiming;
    std::array<InputSelectionMetric,4> inputSelection;
    std::array<TimingMetric,2> cgArrivalTiming;
    std::array<bool,2> cgArrivalValid{};
    bool mmcssApplied=false, highResolutionWait=false;
    unsigned long mmcssError=0, waitTimerError=0;
    bool timerPolicyApplied=false;
    unsigned long timerPolicyError=0;
    unsigned timerResolutionResult=0;
    std::string adapter,error;
};
class Engine {
public:
    Engine();
    ~Engine();
    void start(Configuration);
    void stop();
    Snapshot snapshot() const;
    std::deque<FaultSample> takeFaults();
    void selectPreview(int);
    void setDve(Dve);
    void setKeyFill(KeyFill);
    void setProgramCg(bool);
    void cut();
    void autoMix(unsigned frames);
    void setMuted(bool);
    void setMonitorInterval(unsigned ticks) { monitorInterval_.store(ticks==2||ticks==4?ticks:1); }
    MediaPlayer& player(){return player_;}
private:
    std::atomic<unsigned> monitorInterval_{1};
    MediaPlayer player_;
    void run(Configuration);
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    void* stopEvent_=nullptr;
    bool quit_=false, muted_=true;
    Format format_;
    Switcher switcher_;
    Snapshot snapshot_;
    std::deque<FaultSample> faults_;
};
}
