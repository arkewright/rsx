#include <pch.h>
#include <core/crashhandler.h>
#include <core/version.h>

#ifdef EXCEPTION_HANDLER

#include <csignal>
#include <execinfo.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <ucontext.h>

namespace
{
constexpr int kHandledSignals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE};
std::atomic<bool> g_inCrashHandler{false};

void WriteAllFd(int fd, char const *data, std::size_t len) noexcept
{
    std::size_t written = 0;
    while (written < len)
    {
        ssize_t const n = ::write(fd, data + written, len - written);
        if (n <= 0)
            break;
        written += static_cast<std::size_t>(n);
    }
}

void WriteCStrFd(int fd, char const *str) noexcept
{
    if (str != nullptr)
        WriteAllFd(fd, str, std::strlen(str));
}

char const *SignalName(int sig) noexcept
{
    switch (sig)
    {
    case SIGSEGV: return "SIGSEGV (Segmentation fault)";
    case SIGABRT: return "SIGABRT (Aborted)";
    case SIGBUS:  return "SIGBUS (Bus error)";
    case SIGILL:  return "SIGILL (Illegal instruction)";
    case SIGFPE:  return "SIGFPE (Floating-point exception)";
    default:      return "UNKNOWN SIGNAL";
    }
}

void PosixCrashSignalHandler(int sig, siginfo_t *info, void *ucontextRaw) noexcept
{
    if (g_inCrashHandler.exchange(true))
    {
        ::_exit(128 + sig);
    }

    ::mkdir("latest_crash", 0755);
    int const fd = ::open("latest_crash/rsx_crash.txt", O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd >= 0)
    {
        char headerBuf[512];
        void const *faultAddr = (info != nullptr) ? info->si_addr : nullptr;
        void const *ripAddr = nullptr;
#if defined(__x86_64__)
        if (ucontextRaw != nullptr)
        {
            auto const *uc = static_cast<ucontext_t const *>(ucontextRaw);
            ripAddr = reinterpret_cast<void const *>(uc->uc_mcontext.gregs[REG_RIP]);
        }
#endif
        int const n = std::snprintf(
            headerBuf,
            sizeof(headerBuf),
            "reSource Xtractor (Linux) v%s Crash Report\nSignal: %s (%d)\nFault Address: %p\nInstruction Pointer: %p\n\nBacktrace:\n",
            VERSION_STRING,
            SignalName(sig),
            sig,
            faultAddr,
            ripAddr);
        if (n > 0)
            WriteAllFd(fd, headerBuf, static_cast<std::size_t>(n));

        void *frames[128];
        int const frameCount = ::backtrace(frames, 128);
        if (frameCount > 0)
            ::backtrace_symbols_fd(frames, frameCount, fd);

        WriteCStrFd(fd, "\nMemory Maps (/proc/self/maps):\n");
        int const mapsFd = ::open("/proc/self/maps", O_RDONLY);
        if (mapsFd >= 0)
        {
            char mapBuf[1024];
            for (;;)
            {
                ssize_t const r = ::read(mapsFd, mapBuf, sizeof(mapBuf));
                if (r <= 0)
                    break;
                WriteAllFd(fd, mapBuf, static_cast<std::size_t>(r));
            }
            ::close(mapsFd);
        }
        ::close(fd);
    }

    struct sigaction dfl{};
    dfl.sa_handler = SIG_DFL;
    ::sigemptyset(&dfl.sa_mask);
    ::sigaction(sig, &dfl, nullptr);
    ::raise(sig);
}
} // namespace

void CCrashHandler::Init()
{
    if (initialized)
        return;

    struct sigaction sa{};
    sa.sa_sigaction = &PosixCrashSignalHandler;
    ::sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND;

    for (int const sig : kHandledSignals)
    {
        ::sigaction(sig, &sa, nullptr);
    }
    initialized = true;
}

void CCrashHandler::Shutdown()
{
    if (not initialized)
        return;

    struct sigaction dfl{};
    dfl.sa_handler = SIG_DFL;
    ::sigemptyset(&dfl.sa_mask);
    for (int const sig : kHandledSignals)
    {
        ::sigaction(sig, &dfl, nullptr);
    }
    initialized = false;
}

CCrashHandler g_CrashHandler;

#endif
