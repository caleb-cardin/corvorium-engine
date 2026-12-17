// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"

#include "EASTL/algorithm.h"
#include "EASTL/chrono.h"

export module Time;
import TypeDefs;

namespace Corvorium::Time {
export class CRVM_API FrameTimer {
    using SteadyClock = eastl::chrono::steady_clock;
    using Seconds = eastl::chrono::duration<f64>;
    using Milliseconds = eastl::chrono::duration<f64, eastl::ratio<1, 1000>>;
    using TimePoint = eastl::chrono::time_point<SteadyClock, Seconds>;

    static constexpr f64 kMaxFrameTimeMs{0.250};

public:
    FrameTimer() = default;
    ~FrameTimer() = default;
    FrameTimer(const FrameTimer&) = default;
    FrameTimer(FrameTimer&&) = default;
    FrameTimer& operator=(const FrameTimer&) = default;
    FrameTimer& operator=(FrameTimer&&) = default;

    void Start()
    {
        StartTime = LastTimePoint = eastl::chrono::time_point_cast<Seconds>(SteadyClock::now());
    }

    f64 Tick()
    {
        auto nowTp = eastl::chrono::time_point_cast<Seconds>(SteadyClock::now());
        DeltaSeconds = eastl::chrono::duration_cast<Seconds>(nowTp - LastTimePoint).count();
        DeltaSeconds = eastl::clamp(DeltaSeconds, 0.0, kMaxFrameTimeMs);
        LastTimePoint = nowTp;
        return DeltaSeconds;
    }

    f64 GetDeltaTime() const
    {
        return DeltaSeconds;
    }

    f64 GetElapsedTime() const
    {
        auto nowTp = eastl::chrono::time_point_cast<Seconds>(SteadyClock::now());
        return eastl::chrono::duration_cast<Seconds>(nowTp - StartTime).count();
    }

    f64 GetElapsedFrameTime() const
    {
        return eastl::chrono::duration_cast<Seconds>(LastTimePoint - StartTime).count();
    }

private:
    TimePoint StartTime{};
    TimePoint LastTimePoint{};
    f64 DeltaSeconds{};
};
}
