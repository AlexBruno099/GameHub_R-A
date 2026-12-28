#include "video_channel.h"

#include <flutter/method_channel.h>
#include <flutter/plugin_registrar_windows.h>
#include <flutter/standard_method_codec.h>
#include <flutter/texture_registrar.h>

#include "../../native/texture_frame.h"

namespace {
using Value = flutter::EncodableValue;

class VideoPlugin : public flutter::Plugin {
 public:
  explicit VideoPlugin(flutter::PluginRegistrarWindows* registrar)
      : registrar_(registrar->texture_registrar()),
        channel_(registrar->messenger(), "dev.gamehub/video",
                 &flutter::StandardMethodCodec::GetInstance()) {
    channel_.SetMethodCallHandler([this](const auto& call, auto result) {
      if (call.method_name() == "attach") {
        const auto* address = call.arguments();
        if (!address ||
            (!std::holds_alternative<int64_t>(*address) &&
             !std::holds_alternative<int32_t>(*address)) ||
            address->LongValue() == 0) {
          result->Error("attach", "Invalid native player");
          return;
        }
        Detach();
        auto frame = std::make_shared<TextureFrame>(reinterpret_cast<gh_player*>(
            static_cast<uintptr_t>(address->LongValue())));
        auto buffer = std::make_shared<FlutterDesktopPixelBuffer>();
        buffer->width = TextureFrame::width;
        buffer->height = TextureFrame::height;
        auto texture = std::make_shared<flutter::TextureVariant>(
            flutter::PixelBufferTexture([frame, buffer](size_t, size_t)
                                            -> const FlutterDesktopPixelBuffer* {
              buffer->buffer = frame->CopyPixels();
              return buffer->buffer ? buffer.get() : nullptr;
            }));
        const auto id = registrar_->RegisterTexture(texture.get());
        if (id < 0) {
          result->Error("attach", "Could not register the video texture");
          return;
        }
        texture_ = std::move(texture);
        texture_id_ = id;
        result->Success(Value(id));
      } else if (call.method_name() == "mark") {
        const auto* id = call.arguments();
        const bool marked = texture_ && id &&
            (std::holds_alternative<int64_t>(*id) ||
             std::holds_alternative<int32_t>(*id)) &&
            id->LongValue() == texture_id_ &&
            registrar_->MarkTextureFrameAvailable(texture_id_);
        result->Success(Value(marked));
      } else if (call.method_name() == "detach") {
        Detach();
        result->Success();
      } else {
        result->NotImplemented();
      }
    });
  }

  ~VideoPlugin() override {
    channel_.SetMethodCallHandler(nullptr);
    Detach();
  }

 private:
  void Detach() {
    if (!texture_) return;
    auto retained = std::move(texture_);
    registrar_->UnregisterTexture(texture_id_, [retained] {});
    texture_id_ = -1;
  }

  flutter::TextureRegistrar* registrar_;
  flutter::MethodChannel<Value> channel_;
  std::shared_ptr<flutter::TextureVariant> texture_;
  int64_t texture_id_ = -1;
};
}  // namespace

void RegisterGameHubVideoChannel(flutter::FlutterEngine* engine) {
  auto* registrar = flutter::PluginRegistrarManager::GetInstance()
      ->GetRegistrar<flutter::PluginRegistrarWindows>(
          engine->GetRegistrarForPlugin("GameHubVideo"));
  registrar->AddPlugin(std::make_unique<VideoPlugin>(registrar));
}
