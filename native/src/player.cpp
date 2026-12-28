#include "gamehub_player.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace
{
using Clock = std::chrono::steady_clock;
// One DS video period, based on 560190 system cycles at 33.513982 MHz.
constexpr auto frame_period = std::chrono::nanoseconds(16715113);

struct Request {
    uint32_t action;
    uint64_t ticket;
    std::string path;
};

struct Video {
    gh_nds_video_info info{};
    std::array<uint8_t, GH_PLAYER_FRAME_BYTES> rgba;
};
}

struct gh_player {
    std::atomic_uint32_t refs{1};
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Request> queued;
    bool closing = false;
    uint64_t accepted = 0;
    gh_player_status status{sizeof(gh_player_status), GH_PLAYER_IDLE, GH_NDS_OK, 0, 0, 0, 0};
    std::array<Video, 2> frames;
    Video* latest = &frames[0];
    Video* staging = &frames[1];

    // All fields below are only accessed on the owner thread, apart from joining it.
    gh_nds_session* core = nullptr;
    Clock::time_point next{};
    Clock::time_point fps_since{};
    uint32_t fps_count = 0;
    std::thread worker;

    void run();
    int32_t step();
    int32_t execute(const Request& request, uint32_t& state, bool& publish, bool& discard);
    void restart_clock();
};

void gh_player::restart_clock()
{
    next = fps_since = Clock::now();
    fps_count = 0;
}

int32_t gh_player::step()
{
    const auto result = gh_nds_step(core);
    if (result != GH_NDS_OK)
        return result;
    staging->info.struct_size = sizeof staging->info;
    return gh_nds_copy_video(core, staging->rgba.data(), staging->rgba.size(), &staging->info);
}

int32_t gh_player::execute(const Request& request, uint32_t& state, bool& publish, bool& discard)
{
    int32_t result = GH_NDS_INVALID_STATE;
    switch (request.action) {
    case GH_PLAYER_START:
        if (state == GH_PLAYER_IDLE) {
            result = gh_nds_load_rom(core, request.path.c_str());
            if (result == GH_NDS_OK) {
                result = step();
                publish = result == GH_NDS_OK;
                state = publish ? GH_PLAYER_RUNNING : GH_PLAYER_FAILED;
                restart_clock();
            }
        }
        break;
    case GH_PLAYER_PAUSE:
        if (state == GH_PLAYER_RUNNING) {
            state = GH_PLAYER_PAUSED;
            result = GH_NDS_OK;
        }
        break;
    case GH_PLAYER_RESUME:
        if (state == GH_PLAYER_PAUSED) {
            state = GH_PLAYER_RUNNING;
            restart_clock();
            result = GH_NDS_OK;
        }
        break;
    case GH_PLAYER_RESET:
        if (state == GH_PLAYER_RUNNING || state == GH_PLAYER_PAUSED) {
            result = gh_nds_reset(core);
            if (result == GH_NDS_OK)
                result = step();
            publish = result == GH_NDS_OK;
            if (!publish) {
                state = GH_PLAYER_FAILED;
                discard = true;
            }
            restart_clock();
        }
        break;
    case GH_PLAYER_END:
        result = gh_nds_unload(core);
        if (result == GH_NDS_OK) {
            state = GH_PLAYER_IDLE;
            discard = true;
        }
        break;
    }
    return result;
}

void gh_player::run()
{
    const auto boot = gh_nds_create(GH_NDS_ABI_VERSION, &core);
    std::unique_lock lock(mutex);
    if (boot != GH_NDS_OK) {
        status.result = boot;
        status.state = GH_PLAYER_FAILED;
    }
    while (!closing) {
        if (queued) {
            auto request = std::move(*queued);
            queued.reset();
            auto state = status.state;
            lock.unlock();
            bool publish = false;
            bool discard = false;
            const auto result = core
                ? execute(request, state, publish, discard)
                : GH_NDS_INTERNAL_ERROR;
            lock.lock();
            if (publish) {
                std::swap(latest, staging);
                status.generation = latest->info.generation;
                status.frame = latest->info.frame_number;
                next += frame_period;
            } else if (discard) {
                status.generation = status.frame = 0;
            }
            status.state = state;
            status.result = result;
            status.completed = request.ticket;
            if (state != GH_PLAYER_RUNNING || publish)
                status.fps_milli = 0;
            continue;
        }
        if (status.state != GH_PLAYER_RUNNING) {
            changed.wait(lock, [this] { return closing || queued.has_value(); });
            continue;
        }
        if (changed.wait_until(lock, next, [this] { return closing || queued.has_value(); }))
            continue;

        lock.unlock();
        const auto result = step();
        const auto now = Clock::now();
        lock.lock();
        if (result != GH_NDS_OK) {
            status.state = GH_PLAYER_FAILED;
            status.result = result;
            status.fps_milli = 0;
            continue;
        }
        std::swap(latest, staging);
        status.generation = latest->info.generation;
        status.frame = latest->info.frame_number;
        next = std::max(next + frame_period, now);
        ++fps_count;
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - fps_since);
        if (elapsed.count() >= 500) {
            status.fps_milli = static_cast<uint32_t>(1000000ull * fps_count / elapsed.count());
            fps_since = now;
            fps_count = 0;
        }
    }
    lock.unlock();
    if (core)
        gh_nds_destroy(core);
    lock.lock();
    status = {sizeof(status), GH_PLAYER_CLOSED, GH_NDS_OK, 0, accepted, 0, 0};
}

uint32_t gh_player_abi_version(void) { return GH_PLAYER_ABI_VERSION; }

int32_t gh_player_create(uint32_t version, gh_player** out)
{
    if (!out)
        return GH_NDS_INVALID_ARGUMENT;
    *out = nullptr;
    if (version != GH_PLAYER_ABI_VERSION || gh_nds_abi_version() != GH_NDS_ABI_VERSION)
        return GH_NDS_ABI_MISMATCH;
    try {
        auto player = std::make_unique<gh_player>();
        player->worker = std::thread(&gh_player::run, player.get());
        *out = player.release();
        return GH_NDS_OK;
    } catch (...) {
        return GH_NDS_INTERNAL_ERROR;
    }
}

void gh_player_retain(gh_player* player)
{
    player->refs.fetch_add(1, std::memory_order_relaxed);
}

void gh_player_release(gh_player* player)
{
    if (player->refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
        gh_player_close(player);
        player->worker.join();
        delete player;
    }
}

int32_t gh_player_submit(gh_player* player, uint32_t action, const char* path, uint64_t* ticket)
{
    if (!player || !ticket || action < GH_PLAYER_START || action > GH_PLAYER_END ||
        (action == GH_PLAYER_START && (!path || !*path)))
        return GH_NDS_INVALID_ARGUMENT;
    try {
        std::lock_guard lock(player->mutex);
        if (player->closing || player->status.completed != player->accepted)
            return GH_NDS_INVALID_STATE;
        player->queued.emplace(Request{action, player->accepted + 1, path ? path : ""});
        *ticket = ++player->accepted;
        player->changed.notify_one();
        return GH_NDS_OK;
    } catch (...) {
        return GH_NDS_INTERNAL_ERROR;
    }
}

void gh_player_close(gh_player* player)
{
    std::lock_guard lock(player->mutex);
    player->closing = true;
    player->changed.notify_one();
}

int32_t gh_player_read_status(gh_player* player, gh_player_status* status)
{
    if (!player || !status || status->struct_size < sizeof *status)
        return GH_NDS_INVALID_ARGUMENT;
    std::lock_guard lock(player->mutex);
    *status = player->status;
    return GH_NDS_OK;
}

int32_t gh_player_copy_video(gh_player* player, uint8_t* rgba, uint32_t capacity,
                              gh_nds_video_info* info)
{
    if (!player || !rgba || !info || info->struct_size < sizeof *info)
        return GH_NDS_INVALID_ARGUMENT;
    if (capacity < GH_PLAYER_FRAME_BYTES)
        return GH_NDS_BUFFER_TOO_SMALL;
    std::lock_guard lock(player->mutex);
    if (player->status.frame == 0)
        return GH_NDS_INVALID_STATE;
    std::memcpy(rgba, player->latest->rgba.data(), GH_PLAYER_FRAME_BYTES);
    *info = player->latest->info;
    return GH_NDS_OK;
}
