#include "Platform.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Platform {

	bool flushFileToDisk(const std::filesystem::path& path) {
#ifdef _WIN32
		HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (h == INVALID_HANDLE_VALUE) return false;
		const bool ok = FlushFileBuffers(h) != 0;
		CloseHandle(h);
		return ok;
#else
		const int fd = ::open(path.c_str(), O_WRONLY);
		if (fd < 0) return false;
		const bool ok = ::fsync(fd) == 0;
		::close(fd);
		return ok;
#endif
	}

} // namespace Platform
