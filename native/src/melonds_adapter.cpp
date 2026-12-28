#include "melonds_adapter.h"

#include "Args.h"
#include "NDS.h"
#include "NDS_Header.h"

#include <algorithm>
#include <bit>
#include <cstddef>

namespace
{
using namespace melonDS;
using gamehub::Failure;

constexpr u32 max_rom_bytes = 512 * 1024 * 1024;
static_assert(std::endian::native == std::endian::little);

bool contains(u32 start, u32 size, u32 limit_start, u32 limit_end)
{
    return start >= limit_start && start < limit_end && size != 0 &&
           size <= limit_end - start;
}

bool valid_program(u32 offset, u32 entry, u32 ram, u32 length, u32 rom_size, bool arm7)
{
    if (((offset | ram | length) & 3) != 0 || !contains(offset, length, 0x200, rom_size))
        return false;

    // This revision reads a full 2 KiB boot block for ARM9 in this offset range.
    const bool boot_block = !arm7 && offset >= 0x4000 && offset < 0x8000;
    const u32 copied = boot_block ? std::max(length, 0x800u) : length;
    if (!contains(offset, copied, 0x200, rom_size))
        return false;

    const bool valid_ram = contains(ram, copied, 0x02000000, 0x03000000) ||
                           (arm7 && contains(ram, copied, 0x037f8000, 0x03810000));
    return valid_ram && contains(entry & ~1u, (entry & 1) ? 2u : 4u, ram, ram + length);
}

std::unique_ptr<NDSCart::CartCommon> read_cart(const char* path, gamehub::PlatformContext& platform)
{
    std::error_code error;
    if (!std::filesystem::is_regular_file(gamehub::utf8_path(path), error))
        throw Failure{GH_NDS_IO_ERROR, "ROM is unavailable or is not a regular file"};

    const std::unique_ptr<Platform::FileHandle, decltype(&Platform::CloseFile)> file(
        Platform::OpenFile(path, Platform::Read), Platform::CloseFile);
    if (!file || !Platform::FileSeek(file.get(), 0, Platform::FileSeekOrigin::End))
        throw Failure{GH_NDS_IO_ERROR, "could not open or seek the ROM"};

    const u64 file_size = Platform::FilePosition(file.get());
    if (file_size == static_cast<u64>(-1) ||
        !Platform::FileSeek(file.get(), 0, Platform::FileSeekOrigin::Start))
        throw Failure{GH_NDS_IO_ERROR, "could not determine ROM length"};
    if (file_size < sizeof(NDSHeader) || file_size > max_rom_bytes)
        throw Failure{GH_NDS_INVALID_ROM, "ROM length is outside the supported range"};

    const auto size = static_cast<u32>(file_size);
    NDSHeader header{};
    auto* header_bytes = reinterpret_cast<u8*>(&header);
    if (Platform::FileRead(header_bytes, 1, sizeof header, file.get()) != sizeof header)
        throw Failure{GH_NDS_IO_ERROR, "could not read the complete ROM header"};
    if (CRC16(header_bytes, offsetof(NDSHeader, HeaderCRC16), 0xffff) != header.HeaderCRC16)
        throw Failure{GH_NDS_INVALID_ROM, "ROM header checksum mismatch"};
    if (header.UnitCode != 0 && header.UnitCode != 2)
        throw Failure{GH_NDS_UNSUPPORTED, "this console mode is unavailable in the DS baseline"};
    if (!valid_program(header.ARM9ROMOffset, header.ARM9EntryAddress, header.ARM9RAMAddress,
                       header.ARM9Size, size, false) ||
        !valid_program(header.ARM7ROMOffset, header.ARM7EntryAddress, header.ARM7RAMAddress,
                       header.ARM7Size, size, true))
        throw Failure{GH_NDS_INVALID_ROM, "ROM program sections or entry points are invalid"};

    auto rom = std::make_unique_for_overwrite<u8[]>(size);
    std::copy_n(header_bytes, sizeof header, rom.get());
    const auto tail_size = size - sizeof header;
    if (Platform::FileRead(rom.get() + sizeof header, 1, tail_size, file.get()) != tail_size)
        throw Failure{GH_NDS_IO_ERROR, "could not read the complete ROM"};

    auto cart = NDSCart::ParseROM(std::move(rom), size, &platform);
    if (!cart)
        throw Failure{GH_NDS_INVALID_ROM, "melonDS rejected the cartridge"};
    return cart;
}
}

namespace gamehub
{
Core::Core(const char* path_utf8)
{
    auto cart = read_cart(path_utf8, platform_);
    melonDS::NDSArgs args;
    args.JIT.reset();
    nds_ = std::make_unique<melonDS::NDS>(std::move(args), &platform_);
    nds_->SetNDSCart(std::move(cart));
    reset();
}

Core::~Core()
{
    stop();
}

void Core::reset()
{
    stop();
    if (!nds_->CartInserted())
        throw Failure{GH_NDS_CORE_ERROR, "melonDS has no cartridge inserted"};

    nds_->Reset();
    nds_->NumFrames = 0;
    nds_->NumLagFrames = 0;
    nds_->RTC.SetDateTime(2000, 1, 1, 0, 0, 0);
    nds_->SetKeyMask(0xfff);
    nds_->ReleaseScreen();
    nds_->SetupDirectBoot("game.nds");
    platform_.stop_reason = melonDS::Platform::Unknown;
    nds_->Start();
    started_ = true;
    if (!nds_->IsRunning())
        throw Failure{GH_NDS_CORE_ERROR, "melonDS did not enter the running state"};
}

void Core::stop()
{
    if (started_) {
        // If the core notified us during Stop(), the subsystem shutdown already ran.
        if (nds_->IsRunning() || platform_.stop_reason == melonDS::Platform::Unknown)
            nds_->Stop();
        started_ = false;
    }
}

void Core::step()
{
    if (!nds_->IsRunning())
        throw Failure{GH_NDS_CORE_ERROR, "melonDS is stopped"};

    struct ClearCurrent {
        ~ClearCurrent() { melonDS::NDS::Current = nullptr; }
    } clear_current;
    const auto frames_before = nds_->NumFrames;
    const int front_before = nds_->GPU.FrontBuffer;
    const auto lines = nds_->RunFrame();
    if (!nds_->IsRunning()) {
        using namespace melonDS::Platform;
        switch (platform_.stop_reason) {
        case PowerOff: throw Failure{GH_NDS_CORE_ERROR, "the emulated DS powered off"};
        case GBAModeNotSupported: throw Failure{GH_NDS_UNSUPPORTED, "the ROM requested GBA mode"};
        case BadExceptionRegion: throw Failure{GH_NDS_CORE_ERROR, "melonDS reported a CPU exception"};
        default: throw Failure{GH_NDS_CORE_ERROR, "melonDS stopped during the frame"};
        }
    }
    if (lines == 0 || lines != nds_->GPU.TotalScanlines ||
        nds_->NumFrames != frames_before + 1 || nds_->GPU.FrontBuffer == front_before)
        throw Failure{GH_NDS_CORE_ERROR, "melonDS did not complete a video frame"};
}

void Core::copy_video(uint8_t* rgba) const
{
    const auto& pair = nds_->GPU.Framebuffer[nds_->GPU.FrontBuffer];
    if (!pair[0] || !pair[1])
        throw Failure{GH_NDS_CORE_ERROR, "melonDS has no completed framebuffer pair"};

    for (const auto& screen : pair) {
        for (uint32_t i = 0; i < width * height; ++i) {
            const auto pixel = screen[i];
            *rgba++ = static_cast<uint8_t>(pixel >> 16);
            *rgba++ = static_cast<uint8_t>(pixel >> 8);
            *rgba++ = static_cast<uint8_t>(pixel);
            *rgba++ = static_cast<uint8_t>(pixel >> 24);
        }
    }
}
}
