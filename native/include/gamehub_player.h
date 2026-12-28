#ifndef GAMEHUB_PLAYER_H
#define GAMEHUB_PLAYER_H

#include "gamehub_nds.h"

#if defined(_WIN32)
#  if defined(GH_PLAYER_BUILD_LIBRARY)
#    define GH_PLAYER_API __declspec(dllexport)
#  else
#    define GH_PLAYER_API __declspec(dllimport)
#  endif
#else
#  define GH_PLAYER_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define GH_PLAYER_ABI_VERSION 1u
#define GH_PLAYER_FRAME_BYTES 393216u

typedef struct gh_player gh_player;

enum gh_player_state {
    GH_PLAYER_IDLE = 0, GH_PLAYER_RUNNING = 1, GH_PLAYER_PAUSED = 2,
    GH_PLAYER_FAILED = 3, GH_PLAYER_CLOSED = 4
};
enum gh_player_action {
    GH_PLAYER_START = 1, GH_PLAYER_PAUSE = 2, GH_PLAYER_RESUME = 3,
    GH_PLAYER_RESET = 4, GH_PLAYER_END = 5
};

typedef struct gh_player_status {
    uint32_t struct_size;
    uint32_t state;
    int32_t result;
    uint32_t fps_milli;
    uint64_t completed;
    uint64_t generation;
    uint64_t frame;
} gh_player_status;

GH_PLAYER_API uint32_t gh_player_abi_version(void);
GH_PLAYER_API int32_t gh_player_create(uint32_t version, gh_player** out);
/* Retain only from a live reference. The last release requests shutdown and joins. */
GH_PLAYER_API void gh_player_retain(gh_player* player);
GH_PLAYER_API void gh_player_release(gh_player* player);
/* A single command may be pending or in flight. The path is copied before returning. */
GH_PLAYER_API int32_t gh_player_submit(gh_player* player, uint32_t action,
                                       const char* path, uint64_t* ticket);
GH_PLAYER_API void gh_player_close(gh_player* player);
GH_PLAYER_API int32_t gh_player_read_status(gh_player* player, gh_player_status* status);
/* Copies one immutable pair and its metadata during the same short lock. */
GH_PLAYER_API int32_t gh_player_copy_video(gh_player* player, uint8_t* rgba,
                                           uint32_t capacity, gh_nds_video_info* info);

#ifdef __cplusplus
}
#endif
#endif
