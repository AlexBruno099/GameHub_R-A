#include "gamehub_player.h"

#include <array>
#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <thread>

namespace {
using namespace std::chrono_literals;

void check(bool success, const char* message) {
    if (!success)
        throw std::runtime_error(message);
}

gh_player_status read(gh_player* player) {
    gh_player_status status{};
    status.struct_size = sizeof(status);
    check(gh_player_read_status(player, &status) == GH_NDS_OK, "read_status failed");
    return status;
}

template<class Condition>
gh_player_status wait(gh_player* player, Condition ready) {
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (std::chrono::steady_clock::now() < deadline) {
        const auto status = read(player);
        if (ready(status)) return status;
        std::this_thread::sleep_for(5ms);
    }
    throw std::runtime_error("native player command timed out");
}

gh_player_status command(gh_player* player, uint32_t action, const char* path = nullptr) {
    uint64_t ticket = 0;
    check(gh_player_submit(player, action, path, &ticket) == GH_NDS_OK, "submit failed");
    const auto status = wait(player, [ticket](auto s) { return s.completed == ticket; });
    check(status.result == GH_NDS_OK, "worker returned an error");
    return status;
}

void exercise(const char* rom) {
    gh_player* raw = nullptr;
    check(gh_player_create(GH_PLAYER_ABI_VERSION + 1, &raw) == GH_NDS_ABI_MISMATCH,
          "worker accepted an incompatible ABI");
    check(gh_player_create(GH_PLAYER_ABI_VERSION, &raw) == GH_NDS_OK, "worker create failed");
    std::unique_ptr<gh_player, decltype(&gh_player_release)> player(raw, gh_player_release);
    check(command(raw, GH_PLAYER_START, rom).state == GH_PLAYER_RUNNING, "worker did not start");

    std::atomic<bool> corrupt = false;
    std::atomic<uint32_t> checked = 0;
    std::jthread reader([&](std::stop_token stop) {
        std::array<uint8_t, GH_PLAYER_FRAME_BYTES> bytes{};
        gh_nds_video_info info{};
        while (!stop.stop_requested()) {
            info.struct_size = sizeof(info);
            const auto result = gh_player_copy_video(raw, bytes.data(), bytes.size(), &info);
            if (result == GH_NDS_OK) {
                if (info.width != 256 || info.height != 192 || info.stride_bytes != 1024 ||
                    info.frame_number == 0 || info.generation == 0)
                    corrupt = true;
                if (info.frame_number > 8) {
                    const size_t top = 1024 * 90 + 4 * 100;
                    const size_t bottom = top + info.screen_bytes;
                    if (bytes[top] != 251 || bytes[top + 1] != 0 || bytes[top + 2] != 0 ||
                        bytes[bottom] != 0 || bytes[bottom + 1] != 0 || bytes[bottom + 2] != 251)
                        corrupt = true;
                    ++checked;
                }
            } else if (result != GH_NDS_INVALID_STATE) {
                corrupt = true;
            }
            std::this_thread::sleep_for(2ms);
        }
    });

    for (int attempt = 0; attempt < 3; ++attempt) {
        wait(raw, [](auto s) { return s.frame >= 12; });
        const auto paused = command(raw, GH_PLAYER_PAUSE);
        std::this_thread::sleep_for(60ms);
        check(read(raw).frame == paused.frame, "frame changed while paused");
        const auto reset = command(raw, GH_PLAYER_RESET);
        check(reset.state == GH_PLAYER_PAUSED && reset.frame == 1 &&
              reset.generation > paused.generation, "paused reset did not create a generation");
        check(command(raw, GH_PLAYER_RESUME).state == GH_PLAYER_RUNNING, "resume failed");
    }

    check(command(raw, GH_PLAYER_END).frame == 0, "ended session retained a frame");
    command(raw, GH_PLAYER_START, rom);
    gh_player_close(raw);
    check(wait(raw, [](auto s) { return s.state == GH_PLAYER_CLOSED; }).frame == 0,
          "closed session retained a frame");
    reader.request_stop();
    reader.join();
    check(checked > 0 && !corrupt, "concurrent reader found an invalid video pair");
    std::cout << "result=pass native_worker_resets=3 concurrent_snapshots=" << checked << '\n';
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    try {
        exercise(argv[1]);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
