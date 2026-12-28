#include "melonds_adapter.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

namespace melonDS::Platform
{
namespace
{
std::FILE* stream(FileHandle* file) { return reinterpret_cast<std::FILE*>(file); }
}

FileHandle* OpenFile(const std::string& path, FileMode mode)
{
    if ((mode & Read) == 0 || (mode & (Write | Append)) != 0)
        return nullptr;
#ifdef _WIN32
    auto* file = _wfopen(gamehub::utf8_path(path).c_str(), (mode & Text) ? L"rt" : L"rb");
#else
    auto* file = std::fopen(path.c_str(), (mode & Text) ? "r" : "rb");
#endif
    return reinterpret_cast<FileHandle*>(file);
}

bool CloseFile(FileHandle* file) { return std::fclose(stream(file)) == 0; }
bool IsEndOfFile(FileHandle* file) { return std::feof(stream(file)) != 0; }
bool FileReadLine(char* str, int count, FileHandle* file)
{
    return std::fgets(str, count, stream(file)) != nullptr;
}

u64 FilePosition(FileHandle* file)
{
#ifdef _WIN32
    return static_cast<u64>(_ftelli64(stream(file)));
#else
    return static_cast<u64>(ftello(stream(file)));
#endif
}

bool FileSeek(FileHandle* file, s64 offset, FileSeekOrigin origin)
{
    int whence = SEEK_SET;
    if (origin == FileSeekOrigin::Current)
        whence = SEEK_CUR;
    else if (origin == FileSeekOrigin::End)
        whence = SEEK_END;
#ifdef _WIN32
    return _fseeki64(stream(file), offset, whence) == 0;
#else
    return fseeko(stream(file), offset, whence) == 0;
#endif
}

u64 FileLength(FileHandle* file)
{
    const auto position = FilePosition(file);
    if (position == static_cast<u64>(-1) || !FileSeek(file, 0, FileSeekOrigin::End))
        return 0;
    const auto length = FilePosition(file);
    if (!FileSeek(file, static_cast<s64>(position), FileSeekOrigin::Start) ||
        length == static_cast<u64>(-1))
        return 0;
    return length;
}

void FileRewind(FileHandle* file) { std::rewind(stream(file)); }
u64 FileRead(void* data, u64 size, u64 count, FileHandle* file)
{
    return std::fread(data, size, count, stream(file));
}

bool FileFlush(FileHandle* file) { return std::fflush(stream(file)) == 0; }
// OpenFile only returns read handles in this profile.
u64 FileWrite(const void*, u64, u64, FileHandle*) { return 0; }
u64 FileWriteFormatted(FileHandle*, const char*, ...) { return 0; }

// There is no implicit search for firmware, SD images, or configuration.
FileHandle* OpenLocalFile(const std::string&, FileMode) { return nullptr; }
bool LocalFileExists(const std::string&) { return false; }

struct Thread { std::thread handle; };

Thread* Thread_Create(std::function<void()> func)
{
    return new Thread{std::thread(std::move(func))};
}

void Thread_Wait(Thread* thread)
{
    if (thread->handle.joinable())
        thread->handle.join();
}

void Thread_Free(Thread* thread)
{
    Thread_Wait(thread);
    delete thread;
}

struct Semaphore {
    std::mutex mutex;
    std::condition_variable ready;
    uint64_t count = 0;
};

Semaphore* Semaphore_Create() { return new Semaphore; }
void Semaphore_Free(Semaphore* semaphore) { delete semaphore; }

void Semaphore_Reset(Semaphore* semaphore)
{
    std::lock_guard lock(semaphore->mutex);
    semaphore->count = 0;
}

void Semaphore_Wait(Semaphore* semaphore)
{
    std::unique_lock lock(semaphore->mutex);
    semaphore->ready.wait(lock, [semaphore] { return semaphore->count != 0; });
    --semaphore->count;
}

void Semaphore_Post(Semaphore* semaphore, int count)
{
    if (count <= 0)
        return;
    {
        std::lock_guard lock(semaphore->mutex);
        semaphore->count += static_cast<uint64_t>(count);
    }
    semaphore->ready.notify_all();
}

struct Mutex { std::mutex handle; };
Mutex* Mutex_Create() { return new Mutex; }
void Mutex_Free(Mutex* mutex) { delete mutex; }
void Mutex_Lock(Mutex* mutex) { mutex->handle.lock(); }
void Mutex_Unlock(Mutex* mutex) { mutex->handle.unlock(); }

u64 GetUSCount()
{
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<u64>(std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count());
}

u64 GetMSCount() { return GetUSCount() / 1000; }

void SignalStop(StopReason reason, void* userdata)
{
    static_cast<gamehub::PlatformContext*>(userdata)->stop_reason = reason;
}

void WriteNDSSave(const u8*, u32, u32, u32 length, void* userdata)
{
    if (length != 0)
        static_cast<gamehub::PlatformContext*>(userdata)->save_dirty = true;
}

// The ABI reports structured errors. Upstream format strings can include ROM data.
void Log(LogLevel, const char*, ...) {}

// Headless DS has no host networking, peripherals, firmware persistence, or DSi audio.
void WriteGBASave(const u8*, u32, u32, u32, void*) {}
void WriteFirmware(const Firmware&, u32, u32, void*) {}
void WriteDateTime(int, int, int, int, int, int, void*) {}
void MP_Begin(void*) {}
void MP_End(void*) {}
int MP_SendPacket(u8*, int, u64, void*) { return 0; }
int MP_RecvPacket(u8*, u64*, void*) { return 0; }
int MP_SendCmd(u8*, int, u64, void*) { return 0; }
int MP_SendReply(u8*, int, u64, u16, void*) { return 0; }
int MP_SendAck(u8*, int, u64, void*) { return 0; }
int MP_RecvHostPacket(u8*, u64*, void*) { return 0; }
u16 MP_RecvReplies(u8*, u64, u16, void*) { return 0; }
int Net_SendPacket(u8*, int, void*) { return 0; }
int Net_RecvPacket(u8*, void*) { return 0; }
void Camera_Start(int, void*) {}
void Camera_Stop(int, void*) {}
void Camera_CaptureFrame(int, u32*, int, int, bool, void*) {}
void Mic_Start(void*) {}
void Mic_Stop(void*) {}
int Mic_ReadInput(s16*, int, void*) { return 0; }
bool Addon_KeyDown(KeyType, void*) { return false; }
void Addon_RumbleStart(u32, void*) {}
void Addon_RumbleStop(void*) {}
float Addon_MotionQuery(MotionQueryType, void*) { return 0.0f; }
AACDecoder* AAC_Init() { return nullptr; }
void AAC_DeInit(AACDecoder*) {}
bool AAC_Configure(AACDecoder*, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder*, const void*, int, void*, int) { return false; }
}
