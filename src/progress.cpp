#include "progress.hpp"

#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace relay {
namespace {

namespace fs = std::filesystem;

class SaveLock {
public:
    explicit SaveLock(fs::path path) {
        // The lock file stays in place so all writers lock the same file across replacements.
        path += ".lock";
#ifdef _WIN32
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ != INVALID_HANDLE_VALUE) {
            OVERLAPPED offset{};
            locked_ = LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &offset) != 0;
        }
#else
        handle_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (handle_ >= 0) {
            do {
                locked_ = flock(handle_, LOCK_EX) == 0;
            } while (!locked_ && errno == EINTR);
        }
#endif
    }

    SaveLock(const SaveLock&) = delete;
    SaveLock& operator=(const SaveLock&) = delete;

    ~SaveLock() {
#ifdef _WIN32
        if (handle_ != INVALID_HANDLE_VALUE) {
            OVERLAPPED offset{};
            if (locked_) UnlockFileEx(handle_, 0, 1, 0, &offset);
            CloseHandle(handle_);
        }
#else
        if (handle_ >= 0) close(handle_);
#endif
    }

    explicit operator bool() const { return locked_; }

private:
#ifdef _WIN32
    HANDLE handle_ = INVALID_HANDLE_VALUE;
#else
    int handle_ = -1;
#endif
    bool locked_ = false;
};

bool validScore(std::size_t level, Score score) {
    const std::size_t recordings = level == doubleShadowLevelIndex ? 2 : 1;
    return score.recorded >= recordings && score.recorded <= recordingLimit * recordings && score.replayed > 0 &&
           score.replayed <= std::numeric_limits<std::size_t>::max() - score.recorded;
}

bool readCount(std::istream& input, std::size_t& count) {
    std::string token;
    if (!(input >> token)) return false;
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, count);
    return result.ec == std::errc{} && result.ptr == end;
}

fs::path createSaveDirectory(const fs::path& parent) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::string prefix = ".shadow-relay-" + std::to_string(stamp) + "-";
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto path = parent / (prefix + std::to_string(attempt));
        std::error_code error;
        if (fs::create_directory(path, error)) return path;
        if (error) break;
    }
    return {};
}

// An empty Progress is recoverable. An unreadable file must not be overwritten.
std::optional<Progress> readProgress(const fs::path& path) {
    std::ifstream input(path);
    if (!input) {
        std::error_code error;
        if (fs::exists(path, error) || error) return std::nullopt;
        return Progress{};
    }
    const auto invalidFile = [&input]() -> std::optional<Progress> {
        if (input.bad()) return std::nullopt;
        return Progress{};
    };
    std::string name;
    std::size_t version;
    std::size_t cleared;
    if (!(input >> name) || name != "ShadowRelay" || !readCount(input, version) || version != 1 ||
        !readCount(input, cleared) || cleared > levelCount) {
        return invalidFile();
    }

    Progress progress;
    for (std::size_t level = 0; level < cleared; ++level) {
        Score score;
        if (!readCount(input, score.recorded) || !readCount(input, score.replayed) ||
            !progress.recordClear(level, score)) {
            return invalidFile();
        }
    }

    input >> std::ws;
    if (!input.eof() || input.bad()) return invalidFile();
    return progress;
}

}  // namespace

const std::optional<Score>& Progress::best(std::size_t level) const {
    static const std::optional<Score> empty;
    return level < bestScores_.size() ? bestScores_[level] : empty;
}

bool Progress::unlocked(std::size_t level) const {
    return level < bestScores_.size() && (level == 0 || bestScores_[level - 1].has_value());
}

bool Progress::recordClear(std::size_t level, Score score) {
    if (!unlocked(level) || !validScore(level, score)) return false;

    auto& previous = bestScores_[level];
    if (previous && previous->total() <= score.total()) return false;
    previous = score;
    return true;
}

Progress Progress::load(const fs::path& path) {
    return readProgress(path).value_or(Progress{});
}

bool Progress::save(const fs::path& path) const {
    if (path.filename().empty()) return false;

    const auto parent = path.parent_path();
    std::error_code error;
    if (!parent.empty()) {
        fs::create_directories(parent, error);
        if (error) return false;
    }

    const SaveLock lock(path);
    if (!lock) return false;
    auto merged = readProgress(path);
    if (!merged) return false;
    for (std::size_t level = 0; level < bestScores_.size() && bestScores_[level]; ++level) {
        merged->recordClear(level, *bestScores_[level]);
    }

    // Put the replacement on the same filesystem so the final rename is atomic.
    const auto saveDirectory = createSaveDirectory(parent);
    if (saveDirectory.empty()) return false;
    const auto temporary = saveDirectory / "progress.txt";

    std::size_t cleared = 0;
    while (cleared < merged->bestScores_.size() && merged->bestScores_[cleared]) ++cleared;

    std::ofstream output(temporary);
    output << "ShadowRelay 1 " << cleared << '\n';
    for (std::size_t level = 0; level < cleared; ++level) {
        const auto& score = *merged->bestScores_[level];
        output << score.recorded << ' ' << score.replayed << '\n';
    }
    output.close();

    // Publish only after the entire file was written and closed successfully.
    bool saved = false;
    if (output) {
        fs::rename(temporary, path, error);
        saved = !error;
    }
    fs::remove(temporary, error);
    fs::remove(saveDirectory, error);
    return saved;
}

fs::path defaultProgressPath() {
#ifdef _WIN32
    if (const auto* local = _wgetenv(L"LOCALAPPDATA"); local && *local) {
        return fs::path(local) / "ShadowRelay" / "progress.txt";
    }
    if (const auto* profile = _wgetenv(L"USERPROFILE"); profile && *profile) {
        return fs::path(profile) / "AppData" / "Local" / "ShadowRelay" / "progress.txt";
    }
#else
    if (const auto* data = std::getenv("XDG_DATA_HOME"); data && *data) {
        return fs::path(data) / "ShadowRelay" / "progress.txt";
    }
    if (const auto* home = std::getenv("HOME"); home && *home) {
        return fs::path(home) / ".local" / "share" / "ShadowRelay" / "progress.txt";
    }
#endif
    return fs::path("ShadowRelay") / "progress.txt";
}

}  // namespace relay
