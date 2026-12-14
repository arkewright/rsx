#include <pch.h>
#include <core/cache/cachedb.h>
#include <fcntl.h>
#include <sys/file.h>
#include <game/rtech/utils/utils.h>

namespace
{
struct ScopedLockedFile
{
    int fd{-1};

    explicit ScopedLockedFile(char const *path, std::uint32_t waitIntervalMs, std::uint32_t maxWaitTimeMs)
    {
        fd = ::open(path, O_RDWR | O_CREAT, 0644);
        if (fd < 0)
            return;

        std::uint32_t waited = 0u;
        while (::flock(fd, LOCK_EX | LOCK_NB) != 0)
        {
            if ((errno != EWOULDBLOCK and errno != EAGAIN) or waited > maxWaitTimeMs)
            {
                ::close(fd);
                fd = -1;
                return;
            }
            Sleep(waitIntervalMs);
            waited += waitIntervalMs;
        }
    }

    ~ScopedLockedFile()
    {
        if (fd >= 0)
        {
            ::flock(fd, LOCK_UN);
            ::close(fd);
        }
    }

    ScopedLockedFile(ScopedLockedFile const &) = delete;
    ScopedLockedFile &operator=(ScopedLockedFile const &) = delete;
};
} // namespace

CCacheDBManager g_cacheDBManager;

bool CCacheDBManager::SaveToFile(const std::string& path)
{
	ScopedLockedFile lockedFile{path.c_str(), 250u, 10000u};
	if (lockedFile.fd < 0)
	{
		Log("CACHE: Failed to get a file handle after waiting, cache file will not be updated...\n");
		return false;
	}

	// [rika]: update cache if crc is different
	const size_t currFileCRC = LoadCRCFromFile(path);
	if (currFileCRC > 0 && currFileCRC != m_sourceCRC)
	{
		// [rika]: update cache file from the one on disk
		if (!LoadFromFile(path))
			return false;

		Log("CACHE: Reloaded cache file after being updated by another process...\n");
	}

	// acquire total string size for a buffer
	size_t stringBufSize = 1ull; // we always have a null terminator
	for (const auto& it : m_cacheEntries)
	{
		const CCacheEntry& entry = it.second;
		stringBufSize += entry.origString.length() + 1; // add one for null terminator

		if (!entry.fileName.empty())
		{
			stringBufSize += entry.fileName.length() + 1;
		}
	}

	const uint32_t numMappings = static_cast<uint32_t>(m_cacheEntries.size());

	const size_t fileSize = sizeof(CacheDBHeader_t) + (numMappings * sizeof(CacheHashMapping_t)) + stringBufSize;

	std::shared_ptr<char> fileBuf(new char[fileSize] {}, std::default_delete<char[]>());

	CacheDBHeader_t* const hdr = reinterpret_cast<CacheDBHeader_t* const>(fileBuf.get());
	CacheHashMapping_t* mappings = reinterpret_cast<CacheHashMapping_t*>(&hdr[1]);
	char* strings = reinterpret_cast<char*>(mappings + numMappings);

	uint32_t stringOffset = 1u; // skipping the null terminator
	strings += stringOffset;
	for (const auto& [guid, entry] : m_cacheEntries)
	{
		mappings->guid = entry.guid;
		mappings->strOffset = 0;
		mappings->fileNameOffset = 0;

		// write the asset name
		{
			const uint32_t strLength = static_cast<uint32_t>(entry.origString.length());
			mappings->strOffset = stringOffset;

			if (strncpy_s(strings, stringBufSize - stringOffset, entry.origString.c_str(), strLength))
				Log("CACHE: Failed to save to file; strncpy_s failed for string.\n");

			strings += strLength + 1;
			stringOffset += strLength + 1;
		}

		// write the pakfile name
		if (!entry.fileName.empty())
		{
			const uint32_t strLength = static_cast<uint32_t>(entry.fileName.length());
			mappings->fileNameOffset = stringOffset;

			if(strncpy_s(strings, stringBufSize - stringOffset, entry.fileName.c_str(), strLength))
				Log("CACHE: Failed to save to file; strncpy_s failed for filename.\n");

			strings += strLength + 1;
			stringOffset += strLength + 1;
		}

		mappings++;
	}

	hdr->fileVersion = CACHE_DB_FILE_VERSION;
	hdr->fileCRC = crc32::byteLevel(reinterpret_cast<const uint8_t*>(&hdr[1]), fileSize - sizeof(CacheDBHeader_t));
	hdr->numMappings = numMappings;
	hdr->stringTableOffset = sizeof(CacheDBHeader_t) + (sizeof(CacheHashMapping_t) * numMappings);

	if (::ftruncate(lockedFile.fd, 0) != 0 or ::lseek(lockedFile.fd, 0, SEEK_SET) < 0)
	{
		Log("CACHE: Failed to reset cache file before writing.\n");
		return false;
	}

	std::size_t totalWritten = 0;
	while (totalWritten < fileSize)
	{
		ssize_t const written = ::write(lockedFile.fd, fileBuf.get() + totalWritten, fileSize - totalWritten);
		if (written <= 0)
		{
			if (written < 0 and errno == EINTR)
				continue;
			Log("CACHE: Failed to write cache file bytes.\n");
			return false;
		}
		totalWritten += static_cast<std::size_t>(written);
	}

	return true;
}

bool CCacheDBManager::LoadFromFile(const std::string& path)
{
	if (!std::filesystem::exists(path))
	{
		// if the file doesn't exist yet, save the file immediately with no contents
		// so that there is a base file to build off
		if (!this->SaveToFile(path))
			Log("CACHE: Failed to save initial cache database file.\n");

		return true;
	}

	StreamIO cacheFile(path, eStreamIOMode::Read);

	const uint64_t cacheFileSize = cacheFile.size();

	std::shared_ptr<char> fileData(new char[cacheFileSize] {}, std::default_delete<char[]>());
	cacheFile.read(const_cast<char*>(fileData.get()), cacheFileSize);

	const CacheDBHeader_t* header = reinterpret_cast<const CacheDBHeader_t*>(fileData.get());

	switch (header->fileVersion)
	{
	case CACHE_DB_FILE_VERSION:
	{
		break;
	}
	case 1:
	{
		Log("CACHE: CacheDB file was old version: \"%s\". Upgrading file...\n", path.c_str());

		fileData = UpgradeLegacyFile_V1(path, fileData, cacheFileSize);
		header = reinterpret_cast<const CacheDBHeader_t*>(fileData.get());

		break;
	}
	default:
	{
		Log("CACHE: Failed to load CacheDB file: \"%s\". Invalid version\n", path.c_str());
		return false;
	}
	}

	const uint32_t fileCRC = crc32::byteLevel(reinterpret_cast<const uint8_t*>(&header[1]), cacheFileSize - sizeof(CacheDBHeader_t));
	if (header->fileCRC != fileCRC)
	{
		Log("CACHE: Failed to load CacheDB file: \"%s\". Invalid CRC\n", path.c_str());
		return false;
	}

	m_sourceCRC = header->fileCRC;

	const CacheHashMapping_t* mappings = reinterpret_cast<const CacheHashMapping_t*>(&header[1]);

	for (uint32_t i = 0; i < header->numMappings; ++i)
	{
		const CacheHashMapping_t* mapping = &mappings[i];

		CCacheEntry entry = {};
		entry.guid = mapping->guid;
		entry.origString = header->GetString(mapping->strOffset);
		entry.fileName = header->GetString(mapping->fileNameOffset);

		AddInternal(entry);
	}

	cacheFile.close();

	return true;
}

void CCacheDBManager::Add(const std::string& str)
{
	const uint64_t guid = RTech::StringToGuid(str.c_str());

	AddInternal(CCacheEntry{ guid, str });
}

void CCacheDBManager::Add(const CCacheEntry& entry)
{
	CCacheEntry newEntry = entry;

	// do not trust that the guid has been provided by the caller
	// recalculate just in case! the cost of recalculating the guid is worth it for
	// the assurance that the cache db is consistent.
	newEntry.guid = RTech::StringToGuid(newEntry.origString.c_str());

	AddInternal(newEntry);
}

void CCacheDBManager::AddInternal(const CCacheEntry& entry)
{
	std::unique_lock lock(m_cacheMutex);

	m_cacheEntries.emplace(entry.guid, entry);
}

uint32_t CCacheDBManager::LoadCRCFromFile(const std::string& path) const
{
	if (!std::filesystem::exists(path) || std::filesystem::file_size(path) == 0ull)
	{
		return 0u;
	}

	StreamIO cacheFile(path, eStreamIOMode::Read);

	CacheDBHeader_t tmp;
	cacheFile.read(tmp);
	cacheFile.close();

	return tmp.fileCRC;
}

uint32_t CCacheDBManager::ParseCRCFromFile(const std::string& path) const
{
	constexpr size_t headerSize = sizeof(CacheDBHeader_t);

	assertm(std::filesystem::exists(path), "file should exist by this point");
	const size_t fileSize = std::filesystem::file_size(path) - headerSize;

	if (!fileSize)
	{
		return crc32::crc32InitialValue;
	}

	char* const fileBuf = new char[fileSize];

	StreamIO cacheFile(path, eStreamIOMode::Read);
	cacheFile.seek(headerSize);
	cacheFile.read(fileBuf, fileSize);
	cacheFile.close();

	const uint32_t out = crc32::byteLevel(reinterpret_cast<const uint8_t*>(fileBuf), fileSize);

	delete[] fileBuf;
	return out;
}

std::shared_ptr<char> CCacheDBManager::UpgradeLegacyFile_V1(const std::string& path, std::shared_ptr<char> fileBuf, const size_t fileBufSize) const
{
	assertm(fileBufSize, "invalid buffer size");

	constexpr size_t newHeaderSize = sizeof(CacheDBHeader_t);
	constexpr size_t oldHeaderSize = sizeof(CacheDBHeader_v1_t);
	constexpr size_t sizeDifference = newHeaderSize - oldHeaderSize;

	const size_t bufSize = fileBufSize + sizeDifference;
	std::shared_ptr<char> buf(new char[bufSize] {}, std::default_delete<char[]>());

	CacheDBHeader_t* const newHdr = reinterpret_cast<CacheDBHeader_t* const>(buf.get());
	const CacheDBHeader_v1_t* const oldHdr = reinterpret_cast<const CacheDBHeader_v1_t* const>(fileBuf.get());

	if (memcpy_s(buf.get() + newHeaderSize, bufSize - newHeaderSize, fileBuf.get() + oldHeaderSize, fileBufSize - oldHeaderSize) != 0)
		Log("CACHE: Failed to upgrade legacy file; copy operation failed.\n");

	newHdr->fileVersion = CACHE_DB_FILE_VERSION;
	newHdr->fileCRC = crc32::byteLevel(reinterpret_cast<const uint8_t*>(buf.get()) + newHeaderSize, bufSize - newHeaderSize);
	newHdr->numMappings = oldHdr->numMappings;
	newHdr->stringTableOffset = oldHdr->stringTableOffset + sizeDifference;

	// [rika]: write the new cache file
	StreamIO cacheFile(path, eStreamIOMode::Write);
	cacheFile.write(buf.get(), bufSize);
	cacheFile.close();

	return buf;
}