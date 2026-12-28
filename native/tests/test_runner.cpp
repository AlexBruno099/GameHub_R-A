#include "gamehub_nds.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

#ifdef _MSC_VER
#include <string>
#include <windows.h>
#endif

namespace
{
constexpr uint32_t width = 256;
constexpr uint32_t height = 192;
constexpr uint32_t stride = width * 4;
constexpr uint32_t screen_bytes = stride * height;
constexpr uint32_t fixture_frames = 300;
constexpr uint32_t fixture_warmup = 8;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

struct AbiFailure {
    int32_t code;
    const char* operation;
    std::array<char, 256> message{};
};

void check(int32_t code, const char* operation, const gh_nds_session* session = nullptr)
{
    if (code != GH_NDS_OK) {
        AbiFailure failure{code, operation};
        if (session)
            gh_nds_last_error(session, failure.message.data(), failure.message.size());
        throw failure;
    }
}

using Pixel = std::array<uint8_t, 4>;
// Software melonDS expands the DS's 5-bit channel maximum to 62/63, then to 251/255.
constexpr Pixel red{251, 0, 0, 255};
constexpr Pixel green{0, 251, 0, 255};
constexpr Pixel blue{0, 0, 251, 255};

class FixtureCheck {
public:
    void observe(const uint8_t* rgba, uint32_t frame)
    {
        if (frame <= fixture_warmup)
            return;

        const bool patch_green = std::equal(green.begin(), green.end(), rgba);
        const auto& patch = patch_green ? green : red;
        for (uint32_t y = 0; y < height; ++y) {
            for (uint32_t x = 0; x < width; ++x) {
                const auto offset = y * stride + x * 4;
                const auto& top = x < 16 && y < 16 ? patch : red;
                require(std::equal(top.begin(), top.end(), rgba + offset),
                        "top screen differs from the fixture's red background and 16x16 patch");
                require(std::equal(blue.begin(), blue.end(), rgba + screen_bytes + offset),
                        "bottom screen differs from the fixture's blue background");
            }
        }
        if (observed_ && patch_green != patch_green_) {
            if (last_change_ != 0)
                require(frame - last_change_ == 32, "fixture patch did not alternate every 32 VBlanks");
            last_change_ = frame;
            ++transitions_;
        }
        observed_ = true;
        patch_green_ = patch_green;
    }

    uint32_t finish(uint32_t frame_count) const
    {
        const auto minimum = (frame_count - fixture_warmup) / 32 - 1;
        require(transitions_ >= minimum, "fixture patch did not show enough red/green transitions");
        return transitions_;
    }

private:
    bool observed_ = false;
    bool patch_green_ = false;
    uint32_t last_change_ = 0;
    uint32_t transitions_ = 0;
};

void run(const char* path, uint32_t frames, bool verify_fixture)
{
    require(gh_nds_abi_version() == GH_NDS_ABI_VERSION, "runtime ABI version differs");
    gh_nds_session* handle = nullptr;
    check(gh_nds_create(GH_NDS_ABI_VERSION, &handle), "create");
    std::unique_ptr<gh_nds_session, decltype(&gh_nds_destroy)> session(handle, gh_nds_destroy);
    check(gh_nds_load_rom(handle, path), "load_rom", handle);
    gh_nds_status status{};
    status.struct_size = sizeof status;
    check(gh_nds_get_status(handle, &status), "get_status", handle);
    require(status.state == GH_NDS_READY && status.generation != 0 && status.frame_number == 0,
            "ROM did not start a new ready generation");

    const uint64_t generation = status.generation;
    std::vector<uint8_t> rgba(2 * screen_bytes);
    FixtureCheck fixture;
    for (uint32_t i = 0; i < frames; ++i) {
        const uint32_t frame = i + 1;
        check(gh_nds_step(handle), "step", handle);
        gh_nds_video_info info{};
        info.struct_size = sizeof info;
        check(gh_nds_copy_video(handle, rgba.data(), static_cast<uint32_t>(rgba.size()), &info),
              "copy_video", handle);
        require(info.width == width && info.height == height && info.stride_bytes == stride &&
                info.screen_bytes == screen_bytes && info.pixel_format == GH_NDS_RGBA8888,
                "framebuffer geometry, stride or format differs");
        require(info.frame_number == frame && info.generation == generation, "invalid frame sequence");
        if (verify_fixture)
            fixture.observe(rgba.data(), frame);
    }
    check(gh_nds_get_status(handle, &status), "get_status", handle);
    require(status.state == GH_NDS_READY && status.frame_number == frames &&
            status.generation == generation, "unexpected final session state");
    const auto transitions = verify_fixture ? fixture.finish(frames) : 0;

    check(gh_nds_stop(handle), "stop", handle);
    check(gh_nds_unload(handle), "unload", handle);
    check(gh_nds_destroy(handle), "destroy");
    session.release();

    std::cout << "result=pass mode=" << (verify_fixture ? "fixture" : "frames")
              << " frames=" << frames << " renderer=software width=" << width
              << " height=" << height << " stride=" << stride;
    if (verify_fixture)
        std::cout << " checked_frames=" << frames - fixture_warmup
                  << " patch_transitions=" << transitions
                  << " top_red=251,0,0,255 patch_green=0,251,0,255 bottom_blue=0,0,251,255";
    std::cout << '\n';
}

int usage()
{
    std::cerr << "usage: test_runner <rom.nds> [frames] [--verify-dual-screen]\n"
              << "default frames: 300 (minimum 300 with --verify-dual-screen)\n";
    return 2;
}

int run_cli(int argc, char** argv)
{
    if (argc < 2 || argc > 4)
        return usage();
    uint32_t frames = fixture_frames;
    bool verify_fixture = false;
    int arg = 2;
    if (arg < argc && std::string_view(argv[arg]) != "--verify-dual-screen") {
        const std::string_view count(argv[arg++]);
        const auto parsed = std::from_chars(count.data(), count.data() + count.size(), frames);
        if (parsed.ec != std::errc{} || parsed.ptr != count.data() + count.size() || frames == 0)
            return usage();
    }
    if (arg < argc) {
        verify_fixture = std::string_view(argv[arg++]) == "--verify-dual-screen";
        if (!verify_fixture || arg != argc || frames < fixture_frames)
            return usage();
    }
    try {
        run(argv[1], frames, verify_fixture);
        return 0;
    } catch (const AbiFailure& failure) {
        std::cerr << "result=error status=" << failure.code << " operation=" << failure.operation
                  << " detail=" << failure.message.data() << '\n';
        return 3;
    } catch (const std::exception& failure) {
        std::cerr << "result=error detail=" << failure.what() << '\n';
        return 4;
    }
}
}

#ifdef _MSC_VER
// The narrow argv uses the ANSI code page, but the C ABI takes UTF-8 paths.
int wmain(int argc, wchar_t** wide_argv)
{
    std::vector<std::string> arguments;
    for (int i = 0; i < argc; ++i) {
        const int size = WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string argument(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide_argv[i], -1, argument.data(), size, nullptr, nullptr);
        arguments.push_back(std::move(argument));
    }
    std::vector<char*> argv;
    for (auto& argument : arguments)
        argv.push_back(argument.data());
    return run_cli(argc, argv.data());
}
#else
int main(int argc, char** argv) { return run_cli(argc, argv); }
#endif
