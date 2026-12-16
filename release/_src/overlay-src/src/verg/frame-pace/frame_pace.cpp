#include "frame_pace.h"
#include <Windows.h>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

void frame_pace()
{
    static LARGE_INTEGER qf{};
    static long long t0 = 0;
    static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!qf.QuadPart)
        QueryPerformanceFrequency(&qf);
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (t0 && qf.QuadPart) {
        long long us = (now.QuadPart - t0) * 1000000ll / qf.QuadPart;
        if (us < 1000) {
            LARGE_INTEGER due{};
            due.QuadPart = -((1000 - us) * 10);
            if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(timer, 2);
            else
                Sleep(1);
        }
    }
    QueryPerformanceCounter(&now);
    t0 = now.QuadPart;
}
