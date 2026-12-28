#ifndef GAMEHUB_MELONDS_ADAPTER_H
#define GAMEHUB_MELONDS_ADAPTER_H

#include "gamehub_nds.h"
#include "Platform.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

namespace melonDS { class NDS; }

namespace gamehub
{
inline std::filesystem::path utf8_path(std::string_view path)
{
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

struct Failure {
    int32_t code;
    const char* message;
};

struct PlatformContext {
    melonDS::Platform::StopReason stop_reason = melonDS::Platform::Unknown;
    bool save_dirty = false;
};

class Core {
public:
    static constexpr uint32_t width = 256;
    static constexpr uint32_t height = 192;
    static constexpr uint32_t stride = width * 4;
    static constexpr uint32_t screen_bytes = stride * height;

    explicit Core(const char* path_utf8);
    ~Core();
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    void reset();
    void stop();
    void step();
    void copy_video(uint8_t* rgba) const;
    bool save_dirty() const noexcept { return platform_.save_dirty; }

private:
    PlatformContext platform_;
    std::unique_ptr<melonDS::NDS> nds_;
    bool started_ = false;
};
}
#endif
