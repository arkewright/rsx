#pragma once

#ifdef EXCEPTION_HANDLER

struct CCrashHandler
{
    CCrashHandler() = default;
    ~CCrashHandler() { Shutdown(); }

    void Init();
    void Shutdown();
    bool IsValid() const noexcept { return initialized; }

private:
    bool initialized{false};
};

extern CCrashHandler g_CrashHandler;

#endif
