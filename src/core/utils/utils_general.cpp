#include <pch.h>
#include <core/utils/utils_general.h>

namespace
{
bool IsLinuxTracerPresent()
{
    std::ifstream statusFile("/proc/self/status");
    std::string line;
    while (std::getline(statusFile, line))
    {
        if (line.starts_with("TracerPid:"))
        {
            char const *p = line.c_str() + 10;
            while (*p == ' ' or *p == '\t')
                ++p;
            return std::atoi(p) != 0;
        }
    }
    return false;
}
} // namespace

void WaitForDebugger()
{
    while (not IsLinuxTracerPresent())
    {
        Sleep(1000);
    }
}
