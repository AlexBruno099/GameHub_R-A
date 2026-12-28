#include "melonds_adapter.h"

#include <cstring>
#include <thread>

using gamehub::Core;
using gamehub::Failure;

struct gh_nds_session {
    const std::thread::id owner = std::this_thread::get_id();
    std::unique_ptr<Core> core;
    uint32_t state = GH_NDS_EMPTY;
    uint64_t generation = 0;
    uint64_t frame_number = 0;
    const char* last_error = "";
};

namespace
{
int32_t check_owner(const gh_nds_session* session) noexcept
{
    if (!session)
        return GH_NDS_INVALID_ARGUMENT;
    if (session->owner != std::this_thread::get_id())
        return GH_NDS_WRONG_THREAD;
    return GH_NDS_OK;
}

template<class Operation>
int32_t call(gh_nds_session* session, Operation operation) noexcept
{
    const auto owner = check_owner(session);
    if (owner != GH_NDS_OK)
        return owner;
    try {
        operation(*session);
        session->last_error = "";
        return GH_NDS_OK;
    } catch (const Failure& error) {
        session->last_error = error.message;
        return error.code;
    } catch (const std::bad_alloc&) {
        session->last_error = "memory allocation failed";
        return GH_NDS_INTERNAL_ERROR;
    } catch (...) {
        session->last_error = "native operation failed";
        return GH_NDS_INTERNAL_ERROR;
    }
}

void start_generation(gh_nds_session& session)
{
    session.state = GH_NDS_READY;
    ++session.generation;
    session.frame_number = 0;
}
}

uint32_t gh_nds_abi_version(void) { return GH_NDS_ABI_VERSION; }

int32_t gh_nds_create(uint32_t abi_version, gh_nds_session** out_session)
{
    if (!out_session)
        return GH_NDS_INVALID_ARGUMENT;
    *out_session = nullptr;
    if (abi_version != GH_NDS_ABI_VERSION)
        return GH_NDS_ABI_MISMATCH;
    try {
        *out_session = new gh_nds_session;
        return GH_NDS_OK;
    } catch (...) {
        return GH_NDS_INTERNAL_ERROR;
    }
}

int32_t gh_nds_destroy(gh_nds_session* session)
{
    const auto owner = check_owner(session);
    if (owner != GH_NDS_OK)
        return owner;
    delete session;
    return GH_NDS_OK;
}

int32_t gh_nds_load_rom(gh_nds_session* session, const char* path_utf8)
{
    return call(session, [path_utf8](auto& s) {
        if (!path_utf8 || !*path_utf8)
            throw Failure{GH_NDS_INVALID_ARGUMENT, "a ROM path is required"};
        s.core = std::make_unique<Core>(path_utf8);
        start_generation(s);
    });
}

int32_t gh_nds_step(gh_nds_session* session)
{
    return call(session, [](auto& s) {
        if (s.state != GH_NDS_READY)
            throw Failure{GH_NDS_INVALID_STATE, "stepping requires a ready cartridge"};
        s.state = GH_NDS_ERROR;
        s.core->step();
        s.state = GH_NDS_READY;
        ++s.frame_number;
    });
}

int32_t gh_nds_stop(gh_nds_session* session)
{
    return call(session, [](auto& s) {
        if (!s.core)
            throw Failure{GH_NDS_INVALID_STATE, "there is no cartridge to stop"};
        s.core->stop();
        s.state = GH_NDS_STOPPED;
    });
}

int32_t gh_nds_reset(gh_nds_session* session)
{
    return call(session, [](auto& s) {
        if (!s.core)
            throw Failure{GH_NDS_INVALID_STATE, "there is no cartridge to reset"};
        s.state = GH_NDS_ERROR;
        s.core->reset();
        start_generation(s);
    });
}

int32_t gh_nds_unload(gh_nds_session* session)
{
    return call(session, [](auto& s) {
        s.core.reset();
        s.state = GH_NDS_EMPTY;
        s.frame_number = 0;
    });
}

int32_t gh_nds_get_status(const gh_nds_session* session, gh_nds_status* out_status)
{
    const auto owner = check_owner(session);
    if (owner != GH_NDS_OK)
        return owner;
    if (!out_status || out_status->struct_size < sizeof *out_status)
        return GH_NDS_INVALID_ARGUMENT;
    const uint32_t flags = session->core && session->core->save_dirty()
        ? static_cast<uint32_t>(GH_NDS_SAVE_DIRTY)
        : 0u;
    *out_status = {sizeof *out_status, session->state, flags, 0,
                   session->generation, session->frame_number};
    return GH_NDS_OK;
}

int32_t gh_nds_copy_video(gh_nds_session* session, uint8_t* rgba,
                          uint32_t capacity_bytes, gh_nds_video_info* out_info)
{
    return call(session, [&](auto& s) {
        if (!rgba || !out_info || out_info->struct_size < sizeof *out_info)
            throw Failure{GH_NDS_INVALID_ARGUMENT, "video output buffer or metadata is invalid"};
        if (capacity_bytes < 2 * Core::screen_bytes)
            throw Failure{GH_NDS_BUFFER_TOO_SMALL, "video buffer cannot hold both screens"};
        if (s.state != GH_NDS_READY || s.frame_number == 0)
            throw Failure{GH_NDS_INVALID_STATE, "there is no completed frame in this generation"};
        s.core->copy_video(rgba);
        *out_info = {sizeof *out_info, Core::width, Core::height, Core::stride,
                     GH_NDS_RGBA8888, Core::screen_bytes, s.generation, s.frame_number};
    });
}

int32_t gh_nds_last_error(const gh_nds_session* session, char* buffer, uint32_t capacity_bytes)
{
    const auto owner = check_owner(session);
    if (owner != GH_NDS_OK)
        return owner;
    if (!buffer)
        return GH_NDS_INVALID_ARGUMENT;
    const auto size = std::strlen(session->last_error) + 1;
    if (capacity_bytes < size)
        return GH_NDS_BUFFER_TOO_SMALL;
    std::memcpy(buffer, session->last_error, size);
    return GH_NDS_OK;
}
