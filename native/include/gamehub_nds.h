#ifndef GAMEHUB_NDS_H
#define GAMEHUB_NDS_H

#include <stdint.h>

#if defined(_WIN32)
#  if defined(GH_NDS_BUILD_LIBRARY)
#    define GH_NDS_API __declspec(dllexport)
#  else
#    define GH_NDS_API __declspec(dllimport)
#  endif
#else
#  define GH_NDS_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define GH_NDS_ABI_VERSION 1u

typedef struct gh_nds_session gh_nds_session;

enum gh_nds_result {
    GH_NDS_OK = 0,
    GH_NDS_INVALID_ARGUMENT = 1,
    GH_NDS_ABI_MISMATCH = 2,
    GH_NDS_IO_ERROR = 3,
    GH_NDS_INVALID_ROM = 4,
    GH_NDS_INVALID_STATE = 5,
    GH_NDS_BUFFER_TOO_SMALL = 6,
    GH_NDS_WRONG_THREAD = 7,
    GH_NDS_UNSUPPORTED = 8,
    GH_NDS_CORE_ERROR = 9,
    GH_NDS_INTERNAL_ERROR = 10
};

enum gh_nds_state {
    GH_NDS_EMPTY = 0,
    GH_NDS_READY = 1,
    GH_NDS_STOPPED = 2,
    GH_NDS_ERROR = 3
};

enum gh_nds_pixel_format { GH_NDS_RGBA8888 = 1 };
enum gh_nds_flags { GH_NDS_SAVE_DIRTY = 1u };

typedef struct gh_nds_status {
    uint32_t struct_size;
    uint32_t state;
    uint32_t flags;
    uint32_t reserved;
    uint64_t generation;
    uint64_t frame_number;
} gh_nds_status;

typedef struct gh_nds_video_info {
    uint32_t struct_size;
    uint32_t width;
    uint32_t height;
    uint32_t stride_bytes;
    uint32_t pixel_format;
    uint32_t screen_bytes;
    uint64_t generation;
    uint64_t frame_number;
} gh_nds_video_info;

/* The creating thread owns the handle and must make every call until destroy. */
GH_NDS_API uint32_t gh_nds_abi_version(void);
GH_NDS_API int32_t gh_nds_create(uint32_t abi_version, gh_nds_session** out_session);
GH_NDS_API int32_t gh_nds_destroy(gh_nds_session* session);

/* The UTF-8 path is borrowed during the call. A failed load preserves any loaded ROM. */
GH_NDS_API int32_t gh_nds_load_rom(gh_nds_session* session, const char* path_utf8);
GH_NDS_API int32_t gh_nds_step(gh_nds_session* session);
GH_NDS_API int32_t gh_nds_stop(gh_nds_session* session);
GH_NDS_API int32_t gh_nds_reset(gh_nds_session* session);
GH_NDS_API int32_t gh_nds_unload(gh_nds_session* session);

/* Initialize struct_size to sizeof the supplied struct. Larger structs are accepted. */
GH_NDS_API int32_t gh_nds_get_status(const gh_nds_session* session, gh_nds_status* out_status);

/* Copies top then bottom, tightly packed, into caller memory. Success requires a step
   in the current generation. The two output objects must not overlap. */
GH_NDS_API int32_t gh_nds_copy_video(gh_nds_session* session, uint8_t* rgba,
                                    uint32_t capacity_bytes, gh_nds_video_info* out_info);

/* Copies the last error as a NUL-terminated UTF-8 string. Querying it preserves the error. */
GH_NDS_API int32_t gh_nds_last_error(const gh_nds_session* session, char* buffer,
                                    uint32_t capacity_bytes);

#ifdef __cplusplus
}
#endif
#endif
