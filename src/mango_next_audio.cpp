// Nextbot voice clips. Decode once on selection. A DirectSound secondary
// buffer owns the playback data, so no callback or worker runs in the plugin.
#include "mango_next_audio.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dsound.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

#pragma comment(lib, "dsound.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "user32.lib")

namespace nextbots::audio {
namespace {
using Microsoft::WRL::ComPtr;
using Samples = std::vector<short>;
constexpr DWORD rate = 24000;
constexpr size_t limit = rate * 12;
Samples clip;
ComPtr<IDirectSound8> device;
ComPtr<IDirectSoundBuffer> voice;
const char* stage = "Idle";
HRESULT code = S_OK;
bool report(const char* operation, HRESULT hr = S_OK) {
    stage = operation;
    code = hr;
    return SUCCEEDED(hr);
}

// FreeLibrary can bypass the menu's normal reset(). Releasing the last
// DirectSound device inside DllMain waits for a mixer thread that itself
// needs the loader lock. Keep only the system DLL resident and queue its
// own COM Release operation. No plugin address or buffer outlives unload.
struct DeviceCleanup {
    LPTHREAD_START_ROUTINE release = nullptr;
    bool prepare(IDirectSound8* sound) {
        if (release) return true;
        // IUnknown ABI slot 2 is ULONG WINAPI Release(This), the same
        // calling convention and parameter layout as a Windows work item.
        auto callback = (*reinterpret_cast<LPTHREAD_START_ROUTINE**>(sound))[2];
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(callback), &module)) return false;
        release = callback;
        return true;
    }
    ~DeviceCleanup() {
        if (!device) return;
        voice.Reset();
        QueueUserWorkItem(release, device.Detach(), WT_EXECUTEDEFAULT);
    }
} cleanup;

bool localFile(const std::wstring& path) {
    if (path.size() < 4 || path[1] != L':' || (path[2] != L'\\' && path[2] != L'/') ||
        path.find(L':', 2) != path.npos || path.find(L'\0') != path.npos) return false;
    const std::filesystem::path file(path);
    const auto ext = file.extension().wstring();
    if (_wcsicmp(ext.c_str(), L".wav") && _wcsicmp(ext.c_str(), L".mp3") &&
        _wcsicmp(ext.c_str(), L".m4a") && _wcsicmp(ext.c_str(), L".flac")) return false;
    auto part = file.root_path();
    const UINT drive = GetDriveTypeW(part.c_str());
    if (drive != DRIVE_FIXED && drive != DRIVE_REMOVABLE && drive != DRIVE_RAMDISK) return false;
    WIN32_FILE_ATTRIBUTE_DATA attrs{};
    for (const auto& name : file.relative_path()) {
        if (name == L"..") return false;
        part /= name;
        if (!GetFileAttributesExW(part.c_str(), GetFileExInfoStandard, &attrs) ||
            (attrs.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE))) return false;
    }
    return !(attrs.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !attrs.nFileSizeHigh &&
           attrs.nFileSizeLow > 0 && attrs.nFileSizeLow <= 16 * 1024 * 1024;
}

// The bundled WAV and local recordings in our exact mixer format don't
// need Media Foundation. Skip padded metadata chunks such as LIST and JUNK.
bool pcmWave(const std::wstring& path, Samples& samples) {
    if (_wcsicmp(std::filesystem::path(path).extension().c_str(), L".wav")) return false;
    std::ifstream file(std::filesystem::path(path), std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    struct Chunk { char name[4]; DWORD bytes; } chunk{};
    char kind[4]{};
    if (!file.seekg(0).read(reinterpret_cast<char*>(&chunk), sizeof chunk).read(kind, 4) ||
        std::memcmp(chunk.name, "RIFF", 4) || std::memcmp(kind, "WAVE", 4) ||
        chunk.bytes < 4 || chunk.bytes > 16 * 1024 * 1024 || length < std::streamoff(chunk.bytes) + 8)
        return false;
    DWORD remaining = chunk.bytes - 4;
    bool matched = false;
    for (int i = 0; i < 256 && remaining >= 8; ++i) {
        remaining -= 8;
        if (!file.read(reinterpret_cast<char*>(&chunk), sizeof chunk) ||
            chunk.bytes > remaining || chunk.bytes + (chunk.bytes & 1) > remaining) return false;
        DWORD skip = chunk.bytes + (chunk.bytes & 1);
        remaining -= skip;
        if (!std::memcmp(chunk.name, "fmt ", 4)) {
            WAVEFORMATEX fmt{};
            if (chunk.bytes < 16 || !file.read(reinterpret_cast<char*>(&fmt), 16) ||
                fmt.wFormatTag != WAVE_FORMAT_PCM || fmt.nChannels != 1 || fmt.nSamplesPerSec != rate ||
                fmt.wBitsPerSample != 16 || fmt.nBlockAlign != 2 || fmt.nAvgBytesPerSec != rate * 2)
                return false;
            skip -= 16;
            matched = true;
        } else if (matched && !std::memcmp(chunk.name, "data", 4)) {
            if (chunk.bytes % 2 || chunk.bytes / 2 < rate / 100) return false;
            Samples data(std::min<size_t>(limit, chunk.bytes / 2));
            if (!file.read(reinterpret_cast<char*>(data.data()), data.size() * sizeof(short))) return false;
            samples.swap(data);
            return true;
        }
        if (!file.seekg(skip, std::ios::cur)) return false;
    }
    return false;
}

// Optional on Windows N. Missing codecs/platform must never prevent Mango from loading.
struct Decoder {
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HMODULE platform = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE readers = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<class T> static T proc(HMODULE dll, const char* name) {
        return dll ? reinterpret_cast<T>(GetProcAddress(dll, name)) : nullptr;
    }
    decltype(&MFStartup) start = proc<decltype(start)>(platform, "MFStartup");
    decltype(&MFShutdown) end = proc<decltype(end)>(platform, "MFShutdown");
    decltype(&MFCreateFile) open = proc<decltype(open)>(platform, "MFCreateFile");
    decltype(&MFCreateMediaType) type = proc<decltype(type)>(platform, "MFCreateMediaType");
    decltype(&MFCreateSourceReaderFromByteStream) reader =
        proc<decltype(reader)>(readers, "MFCreateSourceReaderFromByteStream");
    bool active = (SUCCEEDED(com) || com == RPC_E_CHANGED_MODE) && start && end && open && type &&
                  reader && SUCCEEDED(start(MF_VERSION, MFSTARTUP_NOSOCKET));
    ~Decoder() {
        if (active) end();
        if (readers) FreeLibrary(readers);
        if (platform) FreeLibrary(platform);
        if (SUCCEEDED(com)) CoUninitialize();
    }
};

bool decode(const wchar_t* path, Samples& samples) {
    Decoder mf;
    ComPtr<IMFByteStream> file;
    ComPtr<IMFSourceReader> source;
    ComPtr<IMFMediaType> pcm;
    constexpr DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    // Open a file stream explicitly. Never hand a URL to the source resolver.
    if (!mf.active ||
        FAILED(mf.open(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST, MF_FILEFLAGS_NONE, path, &file)) ||
        FAILED(mf.reader(file.Get(), nullptr, &source)) ||
        FAILED(source->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE)) ||
        FAILED(source->SetStreamSelection(stream, TRUE)) ||
        FAILED(mf.type(&pcm)) ||
        FAILED(pcm->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) ||
        FAILED(pcm->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) ||
        FAILED(pcm->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 1)) ||
        FAILED(pcm->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate)) ||
        FAILED(pcm->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)) ||
        FAILED(pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 2)) ||
        FAILED(pcm->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * 2)) ||
        FAILED(source->SetCurrentMediaType(stream, nullptr, pcm.Get()))) return false;

    samples.reserve(limit);
    unsigned empty = 0;
    while (samples.size() < limit) {
        ComPtr<IMFSample> sample;
        DWORD flags = 0;
        if (FAILED(source->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample)) ||
            flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) return false;
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (++empty > 32) return false; // No progress on a corrupt stream.
        if (!sample) continue;
        ComPtr<IMFMediaBuffer> block;
        BYTE* data = nullptr;
        DWORD bytes = 0;
        if (FAILED(sample->ConvertToContiguousBuffer(&block)) ||
            FAILED(block->Lock(&data, nullptr, &bytes))) return false;
        size_t count = std::min<size_t>(bytes / sizeof(short), limit - samples.size());
        if (count) {
            const size_t offset = samples.size();
            samples.resize(offset + count);
            std::memcpy(samples.data() + offset, data, count * sizeof(short));
            empty = 0;
        }
        block->Unlock();
    }
    return samples.size() >= rate / 100;
}

// Equally spaced control points along the original clip. Pitch follows
// playback speed, so a rising question also speeds up towards its ending.
constexpr float curves[][7] = {
    {1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f},
    {.80f, .85f, .90f, 1.f, 1.15f, 1.38f, 1.72f}, // question
    {1.52f, 1.40f, 1.22f, 1.f, .89f, .76f, .62f}, // deflate
    {1.6f, 1.85f, 1.45f, 1.7f, 1.48f, 1.8f, 1.6f}, // squeak
    {.72f, .62f, .8f, .68f, .82f, .73f, .60f}, // growl
    {.9f, 1.55f, .74f, 1.45f, .75f, 1.6f, .89f}, // wobble
};

Samples render(const Samples& in, float gain, float pan, int variation) {
    if (in.empty() || !std::isfinite(gain) || !std::isfinite(pan) || gain <= 0) return {};
    const auto& curve = curves[variation >= 0 && variation <= 5 ? variation : 0];
    gain = std::min(gain, 1.f);
    pan = std::clamp(pan, -1.f, 1.f);
    const float left = gain * std::min(1.f, 1.f - pan);
    const float right = gain * std::min(1.f, 1.f + pan);
    const double length = static_cast<double>(in.size());
    Samples out;
    out.reserve(4 * in.size()); // Minimum speed is 0.6x, two output channels.
    for (double pos = 0; pos < length; ) {
        const size_t i = static_cast<size_t>(pos);
        const float frac = static_cast<float>(pos - i);
        const float value = in[i] + frac * (in[std::min(i + 1, in.size() - 1)] - in[i]);
        const float fade = std::clamp(static_cast<float>(std::min(pos, length - 1 - pos)) / 96.f, 0.f, 1.f);
        out.push_back(static_cast<short>(value * fade * left));
        out.push_back(static_cast<short>(value * fade * right));
        const double t = pos * 6 / length;
        const int k = std::min(5, static_cast<int>(t));
        pos += curve[k] + (curve[k + 1] - curve[k]) * (t - k);
    }
    return out;
}

// DirectSound uses hundredths of a decibel. Never rebuild a playing
// sample when the camera turns or the runner overtakes the player.
LONG attenuation(float value) {
    if (!(value > .00001f)) return DSBVOLUME_MIN;
    return LONG(std::lround(2000.f * std::log10(std::min(value, 1.f))));
}
LONG balance(float pan) {
    return pan < 0 ? attenuation(1.f+pan) : -attenuation(1.f-pan);
}

BOOL CALLBACK findWindow(HWND window, LPARAM param) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER))
        return TRUE;
    *reinterpret_cast<HWND*>(param) = window;
    return FALSE;
}

HWND hostWindow() {
    HWND window = nullptr;
    EnumWindows(findWindow, reinterpret_cast<LPARAM>(&window));
    return window ? window : GetDesktopWindow(); // Windowless test host.
}

// Keep the voice audible while an overlay takes input focus.
constexpr DWORD bufferFlags = DSBCAPS_LOCSOFTWARE | DSBCAPS_CTRLVOLUME |
                              DSBCAPS_CTRLPAN | DSBCAPS_GLOBALFOCUS;

bool submit(const Samples& stereo, float gain, float pan) {
    if (!device) {
        if (!report("DirectSoundCreate8", DirectSoundCreate8(nullptr, &device, nullptr))) return false;
        if (!cleanup.prepare(device.Get())) return report("DirectSound cleanup", E_FAIL);
        if (!report("SetCooperativeLevel", device->SetCooperativeLevel(hostWindow(), DSSCL_NORMAL))) return false;
    }
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
    DSBUFFERDESC desc{};
    desc.dwSize = sizeof(desc);
    desc.dwFlags = bufferFlags;
    desc.dwBufferBytes = static_cast<DWORD>(stereo.size() * sizeof(short));
    desc.lpwfxFormat = &fmt;
    ComPtr<IDirectSoundBuffer> buffer;
    if (!report("CreateSoundBuffer", device->CreateSoundBuffer(&desc, &buffer, nullptr))) return false;
    void* data = nullptr;
    DWORD size = 0;
    if (!report("Lock", buffer->Lock(0, desc.dwBufferBytes, &data, &size, nullptr, nullptr, 0))) return false;
    if (size == desc.dwBufferBytes) std::memcpy(data, stereo.data(), size);
    if (!report("Unlock", buffer->Unlock(data, size, nullptr, 0))) return false;
    if (size != desc.dwBufferBytes) return report("Buffer size", E_FAIL);
    if (!report("SetVolume", buffer->SetVolume(attenuation(gain))) ||
        !report("SetPan", buffer->SetPan(balance(pan))) ||
        !report("Play", buffer->Play(0, 0, 0))) return false;
    voice = std::move(buffer);
    return report("DirectSound");
}

struct Playback {
    float gain, pan;
    int variation;
    bool retried;
} current{};

// Recreate and refill a lost buffer on the default output once per line.
bool recover() {
    stop();
    device.Reset();
    if (current.retried) return false;
    current.retried = true;
    if (submit(render(clip, 1, 0, current.variation), current.gain, current.pan))
        return report("DirectSound reopened");
    device.Reset();
    return false;
}
} // namespace

const char* status() { return stage; }
long result() { return code; }

bool load(const std::wstring& path) {
    reset();
    Samples decoded;
    if (!localFile(path)) return report("Invalid local clip", E_INVALIDARG);
    const bool native = pcmWave(path, decoded);
    if (!native && !decode(path.c_str(), decoded)) return report("Media Foundation decode", E_FAIL);
    clip.swap(decoded);
    return report(native ? "PCM WAV" : "Media Foundation");
}

bool ready() { return !clip.empty(); }

bool playing() {
    if (!voice) return false;
    DWORD state = 0;
    HRESULT hr = voice->GetStatus(&state);
    if (state & DSBSTATUS_BUFFERLOST) hr = DSERR_BUFFERLOST;
    if (FAILED(hr)) {
        report("GetStatus", hr);
        return recover();
    }
    return (state & DSBSTATUS_PLAYING) != 0;
}

bool play(float gain, float pan, int variation) {
    stop();
    if (!std::isfinite(gain) || !std::isfinite(pan) || gain <= 0) return report("Gain or pan", E_INVALIDARG);
    auto stereo = render(clip, 1, 0, variation);
    if (stereo.empty()) return report("No voice clip", E_FAIL);
    current = {gain, pan, variation, false};
    if (submit(stereo, gain, pan)) return true;
    return recover();
}

void position(float gain, float pan) {
    if (!voice || !std::isfinite(gain) || !std::isfinite(pan)) return;
    current.gain = gain;
    current.pan = pan;
    const HRESULT volume = voice->SetVolume(attenuation(gain));
    const HRESULT balanceResult = voice->SetPan(balance(pan));
    if (FAILED(volume) || FAILED(balanceResult)) {
        report("Position", FAILED(volume) ? volume : balanceResult);
        recover();
    }
}

void stop() {
    if (voice) voice->Stop();
    voice.Reset();
}

void reset() {
    stop();
    device.Reset();
    Samples{}.swap(clip);
}
} // namespace nextbots::audio
