#pragma once

#include <cstdint>
#include <vector>
#include <algorithm>
#include <numeric>
#include <chrono>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#endif

namespace akira::core {

struct MemoryStats {
    uint64_t currentWorkingSetBytes{0};
    uint64_t peakWorkingSetBytes{0};
    uint64_t privateUsageBytes{0};

    [[nodiscard]] double WorkingSetMB() const {
        return static_cast<double>(currentWorkingSetBytes) / (1024.0 * 1024.0);
    }
    [[nodiscard]] double PeakWorkingSetMB() const {
        return static_cast<double>(peakWorkingSetBytes) / (1024.0 * 1024.0);
    }
};

struct FrameTimeStats {
    size_t sampleCount{0};
    double meanMs{0.0};
    double minMs{0.0};
    double maxMs{0.0};
    double p95Ms{0.0};
    double p99Ms{0.0};
    double averageFps{0.0};
};

class Profiler {
public:
    static MemoryStats GetProcessMemory() {
        MemoryStats stats{};
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS_EX pmc{};
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
            stats.currentWorkingSetBytes = pmc.WorkingSetSize;
            stats.peakWorkingSetBytes = pmc.PeakWorkingSetSize;
            stats.privateUsageBytes = pmc.PrivateUsage;
        }
#endif
        return stats;
    }

    void RecordFrameTime(double frameTimeMs) {
        m_samples.push_back(frameTimeMs);
    }

    [[nodiscard]] FrameTimeStats ComputeStats() const {
        FrameTimeStats res{};
        if (m_samples.empty()) return res;

        std::vector<double> sorted = m_samples;
        std::sort(sorted.begin(), sorted.end());

        res.sampleCount = sorted.size();
        res.minMs = sorted.front();
        res.maxMs = sorted.back();

        double sum = std::accumulate(sorted.begin(), sorted.end(), 0.0);
        res.meanMs = sum / static_cast<double>(sorted.size());
        res.averageFps = res.meanMs > 0.0001 ? (1000.0 / res.meanMs) : 0.0;

        size_t p95Index = static_cast<size_t>(static_cast<double>(sorted.size()) * 0.95);
        size_t p99Index = static_cast<size_t>(static_cast<double>(sorted.size()) * 0.99);

        if (p95Index >= sorted.size()) p95Index = sorted.size() - 1;
        if (p99Index >= sorted.size()) p99Index = sorted.size() - 1;

        res.p95Ms = sorted[p95Index];
        res.p99Ms = sorted[p99Index];

        return res;
    }

    void Clear() {
        m_samples.clear();
    }

private:
    std::vector<double> m_samples;
};

} // namespace akira::core

