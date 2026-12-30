#include "engine.hpp"
#include <windows.h>
#include <objbase.h>
#include <mmsystem.h>
#include <avrt.h>
#include <cmath>
#include <limits>
namespace sw {
Engine::Engine() : stopEvent_(CreateEventW(nullptr,TRUE,FALSE,nullptr)) {}
Engine::~Engine() { stop();if(stopEvent_)CloseHandle(stopEvent_); }
void Engine::start(Configuration config) {
    stop();
    if(!config.mediaPath.empty()) {
        if(config.receiveOnly)throw std::runtime_error("Internal player is unavailable in card receive-only mode.");
        config.inputs[3]=mediaEndpoint();
    }else if(config.inputs[3].backend=="media")throw std::runtime_error("Select a player file before starting.");
    if(config.receiveOnly) {
        if(config.synthetic) throw std::runtime_error("Receive-only mode cannot use synthetic inputs.");
        validateReceiveRouting(config.inputs,config.mode,config.receiveBackend);
    } else if(!config.synthetic) validateRouting(config.inputs,config.outputs,config.mode);
    { std::lock_guard lock(mutex_); quit_=false;if(stopEvent_)ResetEvent(stopEvent_);format_=Format::of(config.mode);switcher_.reset();snapshot_={};faults_.clear();snapshot_.starting=true;snapshot_.synthetic=config.synthetic;snapshot_.receiveOnly=config.receiveOnly;
      for(int i=0;i<4;++i)snapshot_.assigned[i]=config.synthetic||!config.inputs[i].id.empty();
      for(int i=0;i<2;++i)snapshot_.outputAssigned[i]=!config.synthetic&&!config.receiveOnly&&!config.outputs[i].id.empty();
      if(!config.synthetic)for(int i=0;i<4;++i)if(snapshot_.assigned[i]) {switcher_.preview(i);switcher_.cut();switcher_.preview(i);break;}
      snapshot_.state=switcher_.state(); }
    worker_=std::thread([this,config] { run(config); });
}
void Engine::stop() {
    { std::lock_guard lock(mutex_);quit_=true;if(stopEvent_)SetEvent(stopEvent_); }wake_.notify_all();
    if(worker_.joinable()) worker_.join();
}
std::deque<FaultSample> Engine::takeFaults() {
    std::deque<FaultSample> result;std::lock_guard lock(mutex_);result.swap(faults_);return result;
}
Snapshot Engine::snapshot() const { std::lock_guard lock(mutex_);auto s=snapshot_;s.media=player_.status();return s; }
void Engine::selectPreview(int i) { std::lock_guard lock(mutex_);switcher_.preview(i); }
void Engine::setDve(Dve d) { std::lock_guard lock(mutex_);switcher_.setDve(d); }
void Engine::setKeyFill(KeyFill k) { std::lock_guard lock(mutex_);switcher_.setKeyFill(k); }
void Engine::setProgramCg(bool enabled) { std::lock_guard lock(mutex_);switcher_.setProgramCg(enabled); }
void Engine::cut() { std::lock_guard lock(mutex_);switcher_.cut(); }
void Engine::autoMix(unsigned n) { std::lock_guard lock(mutex_);switcher_.autoMix(n,format_); }
void Engine::setMuted(bool b) { std::lock_guard lock(mutex_);muted_=b; }
void Engine::run(Configuration config) {
    const auto com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    // Keep the requested timer resolution when Windows 11 occludes this app.
    // Only control timer resolution; do not change execution-speed QoS here.
    PROCESS_POWER_THROTTLING_STATE policy{};
    policy.Version=PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    policy.ControlMask=PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    policy.StateMask=0;
    const bool timerPolicyApplied=SetProcessInformation(GetCurrentProcess(),
        ProcessPowerThrottling,&policy,sizeof(policy))!=FALSE;
    const DWORD timerPolicyError=timerPolicyApplied?ERROR_SUCCESS:GetLastError();
    const auto timerResolutionResult=timeBeginPeriod(1);
    { std::lock_guard lock(mutex_);
      snapshot_.timerPolicyApplied=timerPolicyApplied;
      snapshot_.timerPolicyError=timerPolicyError;
      snapshot_.timerResolutionResult=timerResolutionResult; }
    DWORD mmcssTask=0;
    HANDLE mmcss=AvSetMmThreadCharacteristicsW(L"Playback",&mmcssTask);
    const DWORD mmcssError=mmcss?ERROR_SUCCESS:GetLastError();
    HANDLE waitTimer=stopEvent_?CreateWaitableTimerExW(nullptr,nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_MODIFY_STATE|SYNCHRONIZE):nullptr;
    const DWORD waitTimerError=waitTimer?ERROR_SUCCESS:stopEvent_?GetLastError():ERROR_INVALID_HANDLE;
    { std::lock_guard lock(mutex_);
      snapshot_.mmcssApplied=mmcss!=nullptr;snapshot_.mmcssError=mmcssError;
      snapshot_.highResolutionWait=waitTimer!=nullptr;snapshot_.waitTimerError=waitTimerError; }
    // Capture callbacks finish before these queues are destroyed.
    std::array<Mailbox,4> mail;
    std::mutex audioMutex;
    std::array<AudioQueue,4> audio;
    std::array<std::unique_ptr<Input>,4> inputs;
    std::array<std::unique_ptr<Output>,2> outputs;
    const auto format=Format::of(config.mode);
    const bool audioNeeded=!config.receiveOnly&&(config.synthetic||!config.outputs[0].id.empty()||!config.outputs[1].id.empty());
    try {
        if(FAILED(com)) throw std::runtime_error("Unable to initialize COM on video thread.");
        GpuCompositor gpu;gpu.initialize(format,true);
        const bool mediaEnabled=!config.mediaPath.empty();
        if(mediaEnabled)player_.open(config.mediaPath,format,config.mediaLoop);
        if(!config.synthetic) {
            for(int i=0;i<4;++i) {
                if(i==3&&mediaEnabled)continue;
                if(config.inputs[i].id.empty()) continue;
                inputs[i]=makeInput(config.inputs[i]);
                inputs[i]->start(config.inputs[i],format,[&,i](FramePtr f) {
                    if(audioNeeded) { std::lock_guard lock(audioMutex);audio[i].push(f->audio); }
                    mail[i].publish(std::move(f));
                });
            }
            if(!config.receiveOnly)for(int i=0;i<2;++i) if(!config.outputs[i].id.empty()) { outputs[i]=makeOutput(config.outputs[i]);outputs[i]->start(config.outputs[i],format); }
        }
        { std::lock_guard lock(mutex_);snapshot_.starting=false;snapshot_.running=true;snapshot_.adapter=gpu.adapter(); }
        const unsigned outputMask=config.receiveOnly?0u:config.synthetic?3u:
            (outputs[0]?1u:0u)|(outputs[1]?2u:0u);
        FramePool patterns{12};
        std::array<FramePtr,4> frames;
        std::deque<std::pair<uint64_t,std::vector<int32_t>>> mediaAudio;
        double mediaPeak=-120.;
        uint64_t tick=0,overruns=0,audioUnderruns=0;
        auto base=std::chrono::steady_clock::now();
        auto rateTime=base;std::array<uint64_t,4> previousCounts{};std::array<double,4> rates{};
        uint64_t monitorFrames=0,previousMonitorFrames=0;double monitorRate=0;
        std::array<FramePtr,4> lastShown;std::array<uint64_t,4> skipped{};
        TimingMetric wakeTiming,renderTiming;
        std::array<uint64_t,6> previousDrops{},previousAjaHardware{},previousAjaQueue{};
        std::array<InputSelectionMetric,4> inputSelection;
        std::array<TimingMetric,2> cgArrivalTiming;
        std::array<bool,2> cgArrivalValid{};
        while(true) {
            RenderState state;bool muted;
            { std::lock_guard lock(mutex_);if(quit_) break;state=switcher_.state();muted=muted_; }
            auto begin=std::chrono::steady_clock::now();
            wakeTiming.observe(std::chrono::duration<double,std::milli>(begin-(base+tickTime(tick))).count());
            for(int i=0;i<4;++i) {
                if(i==3&&mediaEnabled) {
                    if(tick%format.ticksPerFrame()==0) {
                        const auto sequence=tick/format.ticksPerFrame();
                        auto sample=player_.pull(audioSamples(sequence,format));frames[i]=sample.video;
                        mediaPeak=audioPeakDb(sample.audio);mediaAudio.emplace_back(sequence,std::move(sample.audio));
                        while(mediaAudio.size()>4)mediaAudio.pop_front();
                    }
                }else if(config.synthetic) {
                    if(tick%format.ticksPerFrame()==0) {
                        auto f=patterns.acquire(format);if(!f) throw std::runtime_error("Test source pool exhausted");
                        fillPattern(*f,i,tick);frames[i]=f;
                    }
                } else frames[i]=mail[i].latest();
            }
            const auto selectedAt=std::chrono::steady_clock::now();
            const bool frameBoundary=tick%format.ticksPerFrame()==0;
            for(int i=0;i<4;++i)inputSelection[i].observe(frames[i],selectedAt,frameBoundary);
            for(int bus=0;bus<2;++bus) {
                const auto& key=bus==0?state.program.keyFill:state.preview.keyFill;
                const auto fill=frames[key.fillSource],matte=frames[key.keySource];
                cgArrivalValid[bus]=key.enabled&&fill&&matte&&!fill->persistent&&!matte->persistent;
                if(cgArrivalValid[bus]&&frameBoundary)
                    cgArrivalTiming[bus].observe(std::abs(std::chrono::duration<double,std::milli>(fill->captured-matte->captured).count()));
            }
            // GUI cadence is independent of SDI processing; adjustable without restarting.
            const bool show=tick%monitorInterval_.load()==0;
            if(show)for(int i=0;i<4;++i)if(frames[i]&&frames[i]!=lastShown[i]) {
                if(lastShown[i]&&frames[i]->sequence>lastShown[i]->sequence+1)skipped[i]+=frames[i]->sequence-lastShown[i]->sequence-1;
                lastShown[i]=frames[i];
            }
            const auto gpuBegin=std::chrono::steady_clock::now();
            GpuResult result;
            if(!config.receiveOnly||show) result=gpu.render(frames,state,tick,show,outputMask!=0,outputMask);
            const auto gpuEnd=std::chrono::steady_clock::now();
            std::array<double,2> outputPeaks{-120.,-120.};
            const auto clockFrame=result.output[0]?result.output[0]:result.output[1];
            if(clockFrame) {
                const auto count=audioSamples(clockFrame->sequence,format);
                const auto& audioState=result.outputState;
                std::array<std::vector<int32_t>,4> samples;
                { std::lock_guard lock(audioMutex);
                  for(int i=0;i<4;++i) {
                    samples[i]=audio[i].take(count);
                  } }
                if(mediaEnabled) {
                    const auto seq=clockFrame->sequence;
                    auto found=std::find_if(mediaAudio.begin(),mediaAudio.end(),[&](const auto& a){return a.first==seq;});
                    if(found!=mediaAudio.end())samples[3]=found->second;
                }
                for(int bus=0;bus<2;++bus) {
                    if(!result.output[bus])continue;
                    // The pool created this mutable object; nobody else has received it yet.
                    auto f=std::const_pointer_cast<Frame>(result.output[bus]);f->audio.assign(size_t(count)*2,0);
                    if(!muted) for(size_t k=0;k<f->audio.size();++k) {
                        double sample=0;
                        if(bus==0&&audioState.transitioning) sample=(1.-audioState.mix)*samples[audioState.transitionFrom.background][k]+audioState.mix*double(samples[audioState.transitionTo.background][k]);
                        else sample=samples[bus==0?audioState.program.background:audioState.preview.background][k];
                        f->audio[k]=int32_t(std::clamp(sample,double(INT32_MIN),double(INT32_MAX)));
                    }
                    outputPeaks[bus]=audioPeakDb(f->audio);if(outputs[bus]) outputs[bus]->submit(f);
                }
            }
            std::array<IoStats,6> stats;
            for(int i=0;i<6;++i) {
                if(i<4&&inputs[i]) stats[i]=inputs[i]->stats();
                if(i>=4&&outputs[i-4]) stats[i]=outputs[i-4]->stats();
                if(!stats[i].error.empty()) throw std::runtime_error(stats[i].error);
            }
            if(mediaEnabled) {auto m=player_.status();stats[3].frames=m.frames;stats[3].dropped=stats[3].mediaEmpty=m.underruns;stats[3].audioPeak=mediaPeak;}
            const auto end=std::chrono::steady_clock::now();
            std::array<uint32_t,4> audioBuffered{};uint64_t audioOverflow=0;audioUnderruns=0;
            {std::lock_guard lock(audioMutex);for(int i=0;i<4;++i) {audioBuffered[i]=uint32_t(audio[i].bufferedFrames());audioOverflow+=audio[i].overflowFrames;audioUnderruns+=audio[i].underruns;}}
            const bool newMonitor=!result.monitors[0].rgba.empty();if(newMonitor)++monitorFrames;
            const double rateSeconds=std::chrono::duration<double>(end-rateTime).count();
            if(rateSeconds>=1) {for(int i=0;i<4;++i) {rates[i]=double(stats[i].frames-previousCounts[i])/rateSeconds;previousCounts[i]=stats[i].frames;}monitorRate=double(monitorFrames-previousMonitorFrames)/rateSeconds;previousMonitorFrames=monitorFrames;rateTime=end;}
            renderTiming.observe(std::chrono::duration<double,std::milli>(end-begin).count());
            auto next=base+tickTime(tick+1);
            const double lateMs=std::chrono::duration<double,std::milli>(end-next).count();
            const double outputMs=std::chrono::duration<double,std::milli>(end-gpuEnd).count();
            FaultSample event;bool fault=end>next;
            for(int i=0;i<6;++i) {
                const auto count=stats[i].dropped;
                event.drops[i]=count>=previousDrops[i]?count-previousDrops[i]:count;
                if(stats[i].ajaHardware!=previousAjaHardware[i])event.ajaHardware[i]=stats[i].ajaLastHardware;
                if(stats[i].ajaQueue!=previousAjaQueue[i])event.ajaQueue[i]=stats[i].ajaLastQueue;
                previousAjaHardware[i]=stats[i].ajaHardware;
                previousAjaQueue[i]=stats[i].ajaQueue;
                previousDrops[i]=count;fault|=event.drops[i]!=0;
            }
            if(end>next) {
                ++overruns;
                // Keep the absolute 59.94 Hz clock through ordinary scheduling
                // jitter. Moving the base on every miss permanently slows audio.
                if(end-next>tickTime(4)) {base+=end-next;next=end;}
            }
            { std::unique_lock lock(mutex_);
              const auto& stages=result.stages;
              snapshot_.upload.observe(stages.upload);snapshot_.compose.observe(stages.compose);
              if(stages.cudaUpload.frames) {
                  snapshot_.cudaCopy.observe(stages.cudaUpload.copyMs);
                  snapshot_.cudaWait.observe(stages.cudaUpload.waitMs);
                  snapshot_.cudaMap.observe(stages.cudaUpload.mapMs);
                  snapshot_.cudaUnmap.observe(stages.cudaUpload.unmapMs);
              }
              snapshot_.download.observe(stages.download);snapshot_.monitor.observe(stages.monitor);
              snapshot_.output.observe(outputMs);
              if(lateMs>0)snapshot_.misses.miss(wakeTiming.lastMs,renderTiming.lastMs,
                  std::chrono::duration<double,std::milli>(tickTime(tick+1)-tickTime(tick)).count());
              if(fault) {
                  event.tick=tick+1;event.wake=wakeTiming.lastMs;event.work=renderTiming.lastMs;
                  event.late=std::max(0.,lateMs);event.stages=stages;event.output=outputMs;
                  event.source=std::chrono::duration<double,std::milli>(gpuBegin-begin).count();
                  event.utcMs=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
                  if(faults_.size()>=256){faults_.pop_front();++snapshot_.lostEvents;}
                  faults_.push_back(event);
              }
              snapshot_.wakeTiming=wakeTiming;snapshot_.renderTiming=renderTiming;
              snapshot_.inputSelection=inputSelection;snapshot_.cgArrivalTiming=cgArrivalTiming;snapshot_.cgArrivalValid=cgArrivalValid;
              snapshot_.state=state;snapshot_.ticks=tick+1;snapshot_.overruns=overruns;snapshot_.audioUnderruns=audioUnderruns;
              snapshot_.renderMs=std::chrono::duration<double,std::milli>(end-begin).count();snapshot_.io=stats;
              snapshot_.inputFps=rates;
              snapshot_.monitorFrames=monitorFrames;snapshot_.monitorFps=monitorRate;snapshot_.monitorSkipped=skipped;
              snapshot_.audioBuffered=audioBuffered;snapshot_.audioOverflowFrames=audioOverflow;snapshot_.muted=muted;
              if(clockFrame)snapshot_.outputAudioPeak=outputPeaks;
              snapshot_.sourceMs=std::chrono::duration<double,std::milli>(gpuBegin-begin).count();snapshot_.gpuMs=std::chrono::duration<double,std::milli>(gpuEnd-gpuBegin).count();
              for(int i=0;i<4;++i) snapshot_.signal[i]=frames[i]&&(frames[i]->persistent||end-frames[i]->captured<std::chrono::milliseconds(500));
              if(newMonitor) snapshot_.monitors=std::move(result.monitors);
              switcher_.advance();
              if(waitTimer&&!quit_) {
                  const auto remaining=std::chrono::duration_cast<std::chrono::nanoseconds>(
                      next-std::chrono::steady_clock::now()).count();
                  if(remaining>0) {
                      LARGE_INTEGER due{};due.QuadPart=-((remaining+99)/100);
                      if(SetWaitableTimer(waitTimer,&due,0,nullptr,nullptr,FALSE)) {
                          HANDLE handles[]={stopEvent_,waitTimer};
                          lock.unlock();
                          const auto result=WaitForMultipleObjects(2,handles,FALSE,INFINITE);
                          const DWORD waitError=result==WAIT_FAILED?GetLastError():ERROR_SUCCESS;
                          lock.lock();
                          if(waitError) {
                              snapshot_.waitTimerError=waitError;snapshot_.highResolutionWait=false;
                              CloseHandle(waitTimer);waitTimer=nullptr;
                              wake_.wait_until(lock,next,[&]{return quit_;});
                          }
                      } else {
                          snapshot_.waitTimerError=GetLastError();snapshot_.highResolutionWait=false;
                          CloseHandle(waitTimer);waitTimer=nullptr;
                          wake_.wait_until(lock,next,[&]{return quit_;});
                      }
                  }
              } else wake_.wait_until(lock,next,[&]{return quit_;}); }
            ++tick;
        }
    } catch(const std::exception& e) { std::lock_guard lock(mutex_);snapshot_.error=e.what(); }
    for(auto& in:inputs) if(in) in->stop();
    player_.close();
    for(auto& out:outputs) if(out) out->stop();
    inputs={};outputs={};
    if(waitTimer)CloseHandle(waitTimer);
    if(mmcss)AvRevertMmThreadCharacteristics(mmcss);
    if(timerResolutionResult==TIMERR_NOERROR)timeEndPeriod(1);if(SUCCEEDED(com)) CoUninitialize();
    std::lock_guard lock(mutex_);snapshot_.running=snapshot_.starting=false;
}
}
