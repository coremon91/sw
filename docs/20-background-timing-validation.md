# SW 0.7.3 — background timer policy
Windows 11 may ignore timeBeginPeriod requests when an app is fully occluded or minimized. The engine now explicitly disables PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION, without changing execution-speed QoS. Logs record policy success/error and timeBeginPeriod result. Unsupported/failed policy application remains visible in logs; the engine retains its previous wait path.
Reference: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setprocessinformation

## Validation, 2026-10-23
Release build, 7 CTests, and --self-test-layout passed. Existing distributions were retained; package: dist/SW-0.7.3.
Live UHD2160p59.94, D3D11/CUDA transfer, background IN1, Fill IN2, Key IN4, both CG buses on, output muted, preview interval 1.
Each phase used a 30-second log selection window beginning 3 seconds after the state change. Actual counter intervals were about 29.23 seconds.

| State | Deadline misses added | Render snapshot mean ms | PGM/PVW drops added |
|---|---:|---:|---:|
| Foreground | 0 | 5.84 | 0/0 |
| Partly visible, inactive | 0 | 6.03 | 0/0 |
| Fully occluded | 0 | 6.17 | 0/0 |
| Minimized | 0 | 5.92 | 0/0 |

All selected samples reported successful timer policy and timer resolution requests. Audio underrun/overflow counters did not increase. Initial startup had one PVW drop outside these measurement windows.
The 0.7.2 baseline had 0, 0, 407, 344 deadline misses respectively under the same routing and preview cadence. This supports timer policy as a major contributor to the background scheduling fault. Render means are approximately one-second snapshots, not exhaustive per-frame statistics. External SDI scrolling was not recorded/analyzed, so this is timing validation rather than proof of complete visual symptom removal.

## SW 0.7.4 — multimedia worker and cancellable high-resolution wait
Retains 0.7.3 timer policy. The worker registers with MMCSS Playback and waits on a high-resolution waitable timer plus a manual-reset stop event. The absolute 59.94 tick schedule remains unchanged. Stop signals the event before joining; restart clears it. Failed timer creation/arming/wait falls back to the existing condition-variable path. Timer/MMCSS application and errors are recorded. Handles and MMCSS registration are released on worker exit.

Release build, all 7 CTests, --self-test-layout and --engine (start, live commands, transition, stop) passed. Package: dist/SW-0.7.4. No previous distribution overwritten.

| State | Deadline misses added | Render snapshot mean ms | PGM/PVW drops added |
|---|---:|---:|---:|
| Foreground | 0 | 6.32 | 0/0 |
| Partly visible, inactive | 0 | 6.30 | 0/0 |
| Fully occluded | 0 | 6.40 | 0/0 |
| Minimized | 0 | 6.30 | 0/0 |

Same live configuration and selection method as 0.7.3; approximately 29.23 seconds per counter interval. MMCSS and high-resolution wait successfully applied, policy successful, no audio underrun/overflow increases. These short tests establish no observed regression; they do not demonstrate additional visual improvement over 0.7.3 or long-duration broadcast reliability.

## SW 0.7.5 candidate — per-frame timing and selection diagnostics (NOT live-validated)
Adds cumulative per-tick wake lateness and render duration totals/maxima, plus input sequence reuse/skip/reset counts sampled once per frame (not both interlaced fields). Logs capture-host age and Key/Fill host-arrival delta for PGM/PVW. These are host callback timestamps, not common-source timecode or proof of genlock alignment. The input selection and CG composition algorithm remain unchanged; no additional video buffer is introduced.

Release compilation succeeded. Core, media fixture, media and routing tests passed.
Windows App Control blocked the new timing_metrics test executable and the packaged GUI executable. CUDA transfer, D3D11 transfer and CG GPU tests could not start; Code Integrity events 3033/3077 confirmed signing/policy rejection. No security policy was changed and no alternate launch was attempted after the rejection.
Consequently GUI self-test and ALL FOUR live window-state tests for 0.7.5 are pending. It must not be represented as a verified upgrade or replace the running 0.7.4 deployment.
Candidate package: dist/SW-0.7.5. Source is kept on codex/timing-metrics-075; main remains the verified 0.7.4 revision. The application/control-policy administrator must approve an appropriate signed/allowed build before these tests can continue.

## 2026-12-02 consolidated build validation
The project now builds from project/ with Qt, FFmpeg, CUDA, CMake and AJA SDK inside .deps/, .tools/ and vendor-sdk/. Fresh CMake configuration confirmed all these dependency paths are internal; Visual Studio/Windows SDK and installed DeckLink API remain system dependencies.
Both compile-only and the full scripts/build.ps1 workflow succeeded. All 8 CTests (including timing_metrics) and the packaged GUI self-test passed on this date. No security policy was changed. The prior October App Control rejection was not reproduced in this build.
Packaging created a new timestamped 0.7.5 folder, retaining previous distributions. Hashes of all 15 existing distribution executables matched the pre-move inventory.
Version update script was tested on isolated copied source files: 0.8.0 labels and resource version updated, while real source remained 0.7.5.
Four live SDI window-state tests were NOT run in this file-consolidation task. 0.7.5 remains a live-validation candidate; 0.8 shortcuts are not implemented.
