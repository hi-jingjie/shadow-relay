#include "progress.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

using namespace relay;
namespace fs = std::filesystem;

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::cerr << message << '\n';
    }
}

class TempDirectory {
public:
    TempDirectory() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const auto prefix = fs::temp_directory_path() / ("shadow-relay-progress-test-" + std::to_string(stamp));
        for (int attempt = 0; attempt < 100; ++attempt) {
            path = prefix;
            path += "-" + std::to_string(attempt);
            if (fs::create_directory(path)) return;
        }
        throw std::runtime_error("Could not create a temporary directory for the progress test");
    }

    ~TempDirectory() {
        std::error_code error;
        fs::remove_all(path, error);
    }

    fs::path path;
};

void checkUnlocksAndBestScores() {
    Progress progress;
    expect(progress.unlocked(0) && !progress.unlocked(1) && !progress.best(0),
           "A new game should offer only stage one, with no best score");
    expect(!progress.recordClear(1, {5, 10}), "A locked stage cannot record a clear");
    expect(!progress.unlocked(levelCount) && !progress.best(levelCount) &&
               !progress.recordClear(levelCount, {5, 10}),
           "Out-of-range stage indices should be rejected");
    expect(!progress.recordClear(0, {0, 10}) && !progress.recordClear(0, {5, 0}) &&
               !progress.recordClear(0, {recordingLimit + 1, 10}) &&
               !progress.recordClear(0, {1, std::numeric_limits<std::size_t>::max()}),
           "Impossible step counts should be rejected");
    expect(!progress.best(0) && !progress.unlocked(1), "Invalid results must leave progress alone");

    expect(progress.recordClear(0, {5, 12}) && progress.unlocked(0) && progress.unlocked(1) &&
               !progress.unlocked(2),
           "The first clear should set a best score and unlock exactly the next stage");
    expect(!progress.recordClear(0, {4, 14}) && !progress.recordClear(0, {6, 11}),
           "A worse or tied total should never replace the best score");
    const auto first = progress.best(0);
    expect(first && first->recorded == 5 && first->replayed == 12 && first->total() == 17,
           "The best score should keep the recorded and replayed step counts from the same run");
    expect(progress.recordClear(0, {6, 10}) && progress.best(0) && progress.best(0)->total() == 16,
           "A lower combined total should replace a best score even if one round took more steps");

    for (std::size_t stage = 1; stage < levelCount; ++stage) {
        expect(progress.recordClear(stage, {recordingLimit, 20}) && progress.unlocked(stage),
               "Each later stage should unlock in sequence and remain selectable after clearing");
    }
    expect(!progress.unlocked(levelCount), "Clearing the final stage must not unlock an invalid index");
}

void checkSaveAndLoad(const fs::path& path) {
    auto progress = Progress::load(path);
    expect(progress.unlocked(0) && !progress.unlocked(1) && !progress.best(0),
           "A missing progress file should start a new game");

    expect(progress.recordClear(0, {5, 12}) && progress.recordClear(1, {4, 8}),
           "Two stages should be available to save after two clears");
    expect(progress.save(path), "Saving should create the parent directory and progress file");
    auto saved = Progress::load(path);
    expect(saved.best(0) && saved.best(0)->recorded == 5 && saved.best(0)->replayed == 12 &&
               saved.best(1) && saved.best(1)->total() == 12 && saved.unlocked(2) && !saved.best(2),
           "Loading should restore scores and make the next uncleared stage selectable");

    expect(progress.recordClear(0, {4, 10}) && progress.save(path), "A later save should replace an existing file");
    saved = Progress::load(path);
    expect(saved.best(0) && saved.best(0)->total() == 14 && saved.best(1) && saved.best(1)->total() == 12,
           "Improving one best score should preserve the other saved scores");

#ifdef _WIN32
    HANDLE readLock = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(readLock != INVALID_HANDLE_VALUE, "The test must obtain a read lock on the saved file");
    if (readLock != INVALID_HANDLE_VALUE) {
        expect(progress.recordClear(0, {3, 10}) && !progress.save(path),
               "A read lock should prevent the original progress file from being replaced");
        CloseHandle(readLock);
        saved = Progress::load(path);
        expect(saved.best(0) && saved.best(0)->total() == 14,
               "A failed save must leave the previous best score in the progress file intact");
    }

    auto lockPath = path;
    lockPath += ".lock";
    HANDLE exclusiveLockFile = CreateFileW(lockPath.c_str(), GENERIC_READ, 0,
                                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    expect(exclusiveLockFile != INVALID_HANDLE_VALUE, "The test must be able to block access to the save lock");
    if (exclusiveLockFile != INVALID_HANDLE_VALUE) {
        expect(!progress.save(path), "A lock file that cannot be opened should cause the save to fail");
        CloseHandle(exclusiveLockFile);
        saved = Progress::load(path);
        expect(saved.best(0) && saved.best(0)->total() == 14,
               "Failure to acquire the save lock must leave the saved result intact");
    }
#endif

    for (const char* malformed : {"broken file", "ShadowRelay 1 2\n5 12\n", "ShadowRelay 1 1\n5 0\n",
                                  "ShadowRelay 1 1\n-1 12\n", "ShadowRelay 1 1\n5 12\nextra\n"}) {
        std::ofstream(path) << malformed;
        saved = Progress::load(path);
        expect(saved.unlocked(0) && !saved.unlocked(1) && !saved.best(0),
               "A malformed file should return to a playable game with no partial progress");
    }
}

void checkTwoRecordingSave(const fs::path& path) {
    constexpr auto dualLevel = doubleShadowLevelIndex;
    fs::create_directories(path.parent_path());
    std::ofstream(path) << "ShadowRelay 1 4\n2 12\n4 8\n6 8\n4 8\n";
    auto progress = Progress::load(path);
    expect(progress.best(0) && progress.best(0)->total() == 14 && progress.unlocked(dualLevel),
           "A completed four-level save should retain its scores and unlock level five");
    expect(!progress.recordClear(dualLevel, {1, 8}),
           "A score for two recordings needs at least two recorded turns");
    expect(!progress.recordClear(dualLevel, {recordingLimit * 2 + 1, 8}),
           "A score cannot exceed the two recording limits combined");
    expect(progress.recordClear(dualLevel, {recordingLimit * 2, 8}),
           "A level with two recordings must accept both routes in the same score");
    expect(progress.save(path), "The two-recording score should save");
    const auto reopened = Progress::load(path);
    expect(reopened.best(dualLevel) && reopened.best(dualLevel)->recorded == recordingLimit * 2 &&
               reopened.best(dualLevel)->replayed == 8 && reopened.best(0),
           "Reading the save must preserve old scores and the combined recording count");
}

void checkMergingStaleProgress(const fs::path& path) {
    auto firstWindow = Progress::load(path);
    auto secondWindow = Progress::load(path);
    expect(firstWindow.recordClear(0, {4, 12}) && firstWindow.recordClear(1, {6, 10}) &&
               firstWindow.save(path),
           "The first window should save two cleared stages");
    expect(secondWindow.recordClear(0, {5, 13}) && secondWindow.save(path),
           "The second window should save even when its snapshot is stale");
    auto saved = Progress::load(path);
    expect(saved.best(0) && saved.best(0)->recorded == 4 && saved.best(0)->replayed == 12,
           "A stale snapshot must preserve a better score already saved by another window");
    expect(saved.best(1) && saved.best(1)->total() == 16 && saved.unlocked(2),
           "A stale snapshot must keep stages previously unlocked by another window");

    expect(secondWindow.recordClear(0, {5, 11}) && secondWindow.save(path),
           "A stale window should be able to save a run that ties the score on disk");
    saved = Progress::load(path);
    expect(saved.best(0) && saved.best(0)->recorded == 4 && saved.best(0)->replayed == 12,
           "A tie across windows should preserve the score first saved on disk");

    expect(secondWindow.recordClear(0, {4, 10}) && secondWindow.save(path),
           "A stale window should be able to save a new best score");
    saved = Progress::load(path);
    expect(saved.best(0) && saved.best(0)->total() == 14 && saved.unlocked(2),
           "A better score from a stale window should be saved without relocking stages");
}

}  // namespace

int main() {
#ifdef _WIN32
    if (const auto* localAppData = _wgetenv(L"LOCALAPPDATA"); localAppData && *localAppData) {
        expect(defaultProgressPath() == fs::path(localAppData) / "ShadowRelay" / "progress.txt",
               "Windows progress should be saved under Local AppData by default");
    }
#endif
    const TempDirectory temp;
    checkUnlocksAndBestScores();
    checkSaveAndLoad(temp.path / "new-save-directory" / "progress.txt");
    checkTwoRecordingSave(temp.path / "dual-recording" / "progress.txt");
    checkMergingStaleProgress(temp.path / "shared-save-directory" / "progress.txt");

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Best scores, stage unlocks, and progress-file recovery passed.\n";
}
