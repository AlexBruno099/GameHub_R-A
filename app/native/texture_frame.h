#ifndef GAMEHUB_TEXTURE_FRAME_H
#define GAMEHUB_TEXTURE_FRAME_H

#include <array>
#include "gamehub_player.h"

// Accessed only by the embedder's render thread after registration.
struct TextureFrame {
  static constexpr uint32_t width = 256;
  static constexpr uint32_t height = 384;
  static_assert(width * height * 4 == GH_PLAYER_FRAME_BYTES);

  explicit TextureFrame(gh_player* session) : session(session) {
    gh_player_retain(session);
  }
  ~TextureFrame() { gh_player_release(session); }
  TextureFrame(const TextureFrame&) = delete;
  TextureFrame& operator=(const TextureFrame&) = delete;

  const uint8_t* CopyPixels() {
    gh_nds_video_info info{};
    info.struct_size = sizeof(info);
    if (gh_player_copy_video(session, pixels.data(), GH_PLAYER_FRAME_BYTES, &info) ==
        GH_NDS_OK) {
      valid = info.width == width && info.height * 2 == height &&
              info.stride_bytes == width * 4 && info.pixel_format == GH_NDS_RGBA8888;
    }
    // An unregister already queued on the platform thread may race a final
    // render request after the worker discarded its snapshot.
    return valid ? pixels.data() : nullptr;
  }

 private:
  gh_player* session;
  std::array<uint8_t, GH_PLAYER_FRAME_BYTES> pixels;
  bool valid = false;
};

#endif
