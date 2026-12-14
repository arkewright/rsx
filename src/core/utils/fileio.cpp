#include <pch.h>
#include <core/utils/fileio.h>

namespace
{
std::mutex dirMutex;
}

bool CreateDirectories(const std::filesystem::path& exportPath)
{
    std::lock_guard<std::mutex> lock(dirMutex);
    std::error_code ec;
    if (not std::filesystem::exists(exportPath, ec))
    {
        if (not std::filesystem::create_directories(exportPath, ec) and not std::filesystem::exists(exportPath, ec))
        {
            return false;
        }
    }
    return true;
}

bool RestoreCurrentWorkingDirectory()
{
    std::error_code ec;
    auto const exePath = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (ec or exePath.empty())
    {
        assertm(false, "failed to get process path.");
        return false;
    }

    std::filesystem::current_path(exePath.parent_path(), ec);
    return not ec;
}

namespace FileSystem
{
    bool ReadFileData(const std::string& filePath, std::shared_ptr<char[]>* buffer)
    {
        StreamIO file;
        if (not file.open(filePath, eStreamIOMode::Read))
            return false;

        auto const sz = file.size();
        *buffer = std::shared_ptr<char[]>(new char[sz]);
        file.read(buffer->get(), sz);
        return true;
    }

    bool ReadFileData(const std::string& filePath, std::shared_ptr<char[]>* buffer, size_t readSize)
    {
        StreamIO file;
        if (not file.open(filePath, eStreamIOMode::Read))
            return false;

        readSize = std::clamp<size_t>(readSize, 0u, file.size());

        *buffer = std::shared_ptr<char[]>(new char[readSize]);
        file.read(buffer->get(), readSize);
        return true;
    }
}
