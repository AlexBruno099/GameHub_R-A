#include "gamehub_nds.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __linux__
#include <pthread.h>
#endif

enum { pair_bytes = 2 * 256 * 192 * 4 };
_Static_assert(sizeof(gh_nds_status) == 32, "ABI v1 status layout");
_Static_assert(sizeof(gh_nds_video_info) == 40, "ABI v1 video layout");
_Static_assert(offsetof(gh_nds_video_info, generation) == 24, "ABI v1 generation offset");

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "C ABI check failed at line %d: %s\n", __LINE__, #condition); \
        goto cleanup; \
    } \
} while (0)

static int32_t step_eight(gh_nds_session* session)
{
    for (int i = 0; i < 8; ++i) {
        const int32_t result = gh_nds_step(session);
        if (result != GH_NDS_OK)
            return result;
    }
    return GH_NDS_OK;
}

#ifdef __linux__
struct owner_check {
    gh_nds_session* session;
    int32_t step_result;
    int32_t destroy_result;
};

static void* call_from_non_owner(void* context)
{
    struct owner_check* check = context;
    check->step_result = gh_nds_step(check->session);
    check->destroy_result = gh_nds_destroy(check->session);
    return NULL;
}
#endif

int main(int argc, char** argv)
{
    if (argc != 3)
        return EXIT_FAILURE;

    int result = EXIT_FAILURE;
    gh_nds_session* session = NULL;
    gh_nds_session* separate = NULL;
    uint8_t* guarded = malloc(pair_bytes + 2);
    uint8_t* original = malloc(pair_bytes);
    char error[256];
    char short_error[1] = {'!'};
    gh_nds_status status = {.struct_size = sizeof(status)};
    gh_nds_video_info info = {.struct_size = sizeof(info)};

    CHECK(guarded && original);
    memset(guarded, 0xa5, pair_bytes + 2);
    CHECK(gh_nds_abi_version() == GH_NDS_ABI_VERSION);
    CHECK(gh_nds_create(GH_NDS_ABI_VERSION + 1, &session) == GH_NDS_ABI_MISMATCH && !session);
    CHECK(gh_nds_create(GH_NDS_ABI_VERSION, NULL) == GH_NDS_INVALID_ARGUMENT);
    CHECK(gh_nds_create(GH_NDS_ABI_VERSION, &session) == GH_NDS_OK);
    CHECK(gh_nds_get_status(session, &status) == GH_NDS_OK);
    CHECK(status.state == GH_NDS_EMPTY && status.generation == 0 && status.frame_number == 0);
    status.struct_size = 1;
    CHECK(gh_nds_get_status(session, &status) == GH_NDS_INVALID_ARGUMENT);
    status.struct_size = sizeof(status);
    CHECK(gh_nds_step(session) == GH_NDS_INVALID_STATE);
    CHECK(gh_nds_reset(session) == GH_NDS_INVALID_STATE);
    CHECK(gh_nds_load_rom(session, "") == GH_NDS_INVALID_ARGUMENT);
    CHECK(gh_nds_load_rom(session, argv[1]) == GH_NDS_OK);
#ifdef __linux__
    struct owner_check owner = {.session = session};
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, call_from_non_owner, &owner) == 0);
    CHECK(pthread_join(thread, NULL) == 0);
    // Do not touch the pointer if a regression destroyed it on the wrong thread.
    if (owner.destroy_result == GH_NDS_OK)
        session = NULL;
    CHECK(owner.step_result == GH_NDS_WRONG_THREAD && owner.destroy_result == GH_NDS_WRONG_THREAD);
#endif
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_INVALID_STATE);
    CHECK(step_eight(session) == GH_NDS_OK);

    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes - 1, &info) == GH_NDS_BUFFER_TOO_SMALL);
    CHECK(info.width == 0 && guarded[1] == 0xa5 && guarded[pair_bytes] == 0xa5);
    CHECK(gh_nds_last_error(session, short_error, sizeof(short_error)) == GH_NDS_BUFFER_TOO_SMALL);
    CHECK(short_error[0] == '!');
    CHECK(gh_nds_last_error(session, error, sizeof(error)) == GH_NDS_OK && error[0] != '\0');
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_OK);
    CHECK(guarded[0] == 0xa5 && guarded[pair_bytes + 1] == 0xa5);
    CHECK(info.width == 256 && info.height == 192 && info.stride_bytes == 1024);
    CHECK(info.pixel_format == GH_NDS_RGBA8888 && info.screen_bytes == pair_bytes / 2);
    CHECK(info.generation == 1 && info.frame_number == 8);
    memcpy(original, guarded + 1, pair_bytes);

    CHECK(gh_nds_load_rom(session, argv[2]) == GH_NDS_IO_ERROR);
    CHECK(gh_nds_get_status(session, &status) == GH_NDS_OK);
    CHECK(status.state == GH_NDS_READY && status.generation == 1 && status.frame_number == 8);
    CHECK(gh_nds_last_error(session, error, sizeof(error)) == GH_NDS_OK && error[0] != '\0');
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_OK);
    CHECK(memcmp(original, guarded + 1, pair_bytes) == 0);

    CHECK(gh_nds_create(GH_NDS_ABI_VERSION, &separate) == GH_NDS_OK);
    CHECK(gh_nds_load_rom(separate, argv[1]) == GH_NDS_OK);
    CHECK(gh_nds_step(separate) == GH_NDS_OK);
    CHECK(gh_nds_destroy(separate) == GH_NDS_OK);
    separate = NULL;
    CHECK(gh_nds_step(session) == GH_NDS_OK);
    CHECK(gh_nds_stop(session) == GH_NDS_OK);
    CHECK(gh_nds_stop(session) == GH_NDS_OK);
    CHECK(gh_nds_get_status(session, &status) == GH_NDS_OK && status.state == GH_NDS_STOPPED);
    CHECK(gh_nds_step(session) == GH_NDS_INVALID_STATE);
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_INVALID_STATE);

    for (uint64_t generation = 2; generation <= 9; ++generation) {
        CHECK(gh_nds_reset(session) == GH_NDS_OK);
        CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_INVALID_STATE);
        CHECK(step_eight(session) == GH_NDS_OK);
        CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_OK);
        CHECK(info.generation == generation && info.frame_number == 8);
        CHECK(memcmp(original, guarded + 1, pair_bytes) == 0);
    }

    CHECK(gh_nds_unload(session) == GH_NDS_OK);
    CHECK(gh_nds_unload(session) == GH_NDS_OK);
    CHECK(gh_nds_get_status(session, &status) == GH_NDS_OK);
    CHECK(status.state == GH_NDS_EMPTY && status.frame_number == 0 && status.generation == 9);
    CHECK(gh_nds_load_rom(session, argv[1]) == GH_NDS_OK);
    CHECK(step_eight(session) == GH_NDS_OK);
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_OK);
    CHECK(info.generation == 10 && info.frame_number == 8);
    CHECK(memcmp(original, guarded + 1, pair_bytes) == 0);
    CHECK(gh_nds_destroy(session) == GH_NDS_OK);
    session = NULL;
    CHECK(gh_nds_create(GH_NDS_ABI_VERSION, &session) == GH_NDS_OK);
    CHECK(gh_nds_load_rom(session, argv[1]) == GH_NDS_OK);
    CHECK(step_eight(session) == GH_NDS_OK);
    CHECK(gh_nds_copy_video(session, guarded + 1, pair_bytes, &info) == GH_NDS_OK);
    CHECK(info.generation == 1 && info.frame_number == 8);
    CHECK(memcmp(original, guarded + 1, pair_bytes) == 0);
    CHECK(gh_nds_destroy(session) == GH_NDS_OK);
    session = NULL;
    puts("result=pass abi=1 resets=8 reloads=1 recreations=1 snapshots_match=yes");
    result = EXIT_SUCCESS;

cleanup:
    if (session)
        gh_nds_destroy(session);
    if (separate)
        gh_nds_destroy(separate);
    free(original);
    free(guarded);
    return result;
}
