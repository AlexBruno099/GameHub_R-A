#include "video_channel.h"

#include <new>

#include "../../native/texture_frame.h"

struct GameHubTexture {
  FlPixelBufferTexture parent;
  TextureFrame* frame;
};
struct GameHubTextureClass {
  FlPixelBufferTextureClass parent;
};

G_DEFINE_TYPE(GameHubTexture, game_hub_texture, fl_pixel_buffer_texture_get_type())

static gboolean copy_pixels(FlPixelBufferTexture* texture, const uint8_t** out,
                            uint32_t* width, uint32_t* height, GError**) {
  auto* self = reinterpret_cast<GameHubTexture*>(texture);
  const auto* pixels = self->frame->CopyPixels();
  if (!pixels) return FALSE;
  *out = pixels;
  *width = TextureFrame::width;
  *height = TextureFrame::height;
  return TRUE;
}

static void dispose_texture(GObject* object) {
  auto* self = reinterpret_cast<GameHubTexture*>(object);
  delete self->frame;
  self->frame = nullptr;
  G_OBJECT_CLASS(game_hub_texture_parent_class)->dispose(object);
}

static void game_hub_texture_init(GameHubTexture* self) { self->frame = nullptr; }

static void game_hub_texture_class_init(GameHubTextureClass* klass) {
  FL_PIXEL_BUFFER_TEXTURE_CLASS(klass)->copy_pixels = copy_pixels;
  G_OBJECT_CLASS(klass)->dispose = dispose_texture;
}

namespace {
struct VideoChannel {
  FlTextureRegistrar* registrar;
  FlTexture* texture = nullptr;

  explicit VideoChannel(FlTextureRegistrar* registrar)
      : registrar(FL_TEXTURE_REGISTRAR(g_object_ref(registrar))) {}
  ~VideoChannel() {
    Detach();
    g_object_unref(registrar);
  }

  void Detach() {
    if (!texture) return;
    fl_texture_registrar_unregister_texture(registrar, texture);
    g_clear_object(&texture);
  }
};

void handle_call(FlMethodChannel*, FlMethodCall* call, gpointer data) {
  auto& video = *static_cast<VideoChannel*>(data);
  const char* method = fl_method_call_get_name(call);
  FlValue* argument = fl_method_call_get_args(call);
  if (g_str_equal(method, "attach")) {
    if (!argument || fl_value_get_type(argument) != FL_VALUE_TYPE_INT ||
        fl_value_get_int(argument) == 0) {
      fl_method_call_respond_error(call, "attach", "Invalid native player", nullptr, nullptr);
      return;
    }
    video.Detach();
    auto* address = reinterpret_cast<gh_player*>(
        static_cast<uintptr_t>(fl_value_get_int(argument)));
    auto* texture = reinterpret_cast<GameHubTexture*>(
        g_object_new(game_hub_texture_get_type(), nullptr));
    texture->frame = new (std::nothrow) TextureFrame(address);
    if (!texture->frame ||
        !fl_texture_registrar_register_texture(video.registrar, FL_TEXTURE(texture))) {
      g_object_unref(texture);
      fl_method_call_respond_error(call, "attach", "Could not register the video texture", nullptr, nullptr);
      return;
    }
    video.texture = FL_TEXTURE(texture);
    g_autoptr(FlValue) id = fl_value_new_int(fl_texture_get_id(video.texture));
    fl_method_call_respond_success(call, id, nullptr);
  } else if (g_str_equal(method, "mark")) {
    const bool marked = video.texture && argument &&
        fl_value_get_type(argument) == FL_VALUE_TYPE_INT &&
        fl_value_get_int(argument) == fl_texture_get_id(video.texture) &&
        fl_texture_registrar_mark_texture_frame_available(video.registrar, video.texture);
    g_autoptr(FlValue) success = fl_value_new_bool(marked);
    fl_method_call_respond_success(call, success, nullptr);
  } else if (g_str_equal(method, "detach")) {
    video.Detach();
    fl_method_call_respond_success(call, nullptr, nullptr);
  } else {
    fl_method_call_respond_not_implemented(call, nullptr);
  }
}
}  // namespace

void gamehub_register_video_channel(FlEngine* engine) {
  g_autoptr(FlStandardMethodCodec) codec = fl_standard_method_codec_new();
  g_autoptr(FlMethodChannel) channel = fl_method_channel_new(
      fl_engine_get_binary_messenger(engine), "dev.gamehub/video", FL_METHOD_CODEC(codec));
  fl_method_channel_set_method_call_handler(
      channel, handle_call, new VideoChannel(fl_engine_get_texture_registrar(engine)),
      [](gpointer data) { delete static_cast<VideoChannel*>(data); });
}
