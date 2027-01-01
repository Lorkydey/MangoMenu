// Silent Windows integration test. cl /std:c++17 /EHsc /O2 /MT tests\next_audio.cpp
#include "../src/mango_next_audio.cpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <limits>
#include <set>

using namespace nextbots::audio;
namespace fs = std::filesystem;

namespace {
void wave(const fs::path& path, DWORD hz, WORD channels, DWORD seconds, bool metadata = false) {
    // PCM DC steps and silence only. No sound is sent to the output device.
    std::vector<short> data(hz * channels * seconds);
    std::fill_n(data.begin(), hz * channels / 2, short(12000));
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM, channels, hz, hz * channels * 2, WORD(channels * 2), 16, 0};
    DWORD bytes = DWORD(data.size() * sizeof(short)), size = bytes + 36, formatSize = 16;
    if (metadata) size += 14;
    std::ofstream out(path, std::ios::binary);
    out.write("RIFF", 4).write(reinterpret_cast<char*>(&size), 4).write("WAVEfmt ", 8);
    out.write(reinterpret_cast<char*>(&formatSize), 4).write(reinterpret_cast<char*>(&fmt), 16);
    if (metadata) out.write("JUNK\x05\0\0\0hello\0", 14);
    out.write("data", 4).write(reinterpret_cast<char*>(&bytes), 4);
    out.write(reinterpret_cast<char*>(data.data()), bytes);
    assert(out.good());
}

// Optional, for hosts with an audio device. Only submit zeroed samples.
void silentDevice() {
    reset();
    clip.assign(rate * 2, 0);
    assert(play(1, 0, 3) && playing() && result() == S_OK);
    DSBCAPS caps{};
    caps.dwSize = sizeof caps;
    assert(SUCCEEDED(voice->GetCaps(&caps)) && (caps.dwFlags & DSBCAPS_GLOBALFOCUS));
    DWORD cursor = 0;
    Sleep(100);
    assert(SUCCEEDED(voice->GetCurrentPosition(&cursor, nullptr)) && cursor > 0);
    position(.5f, -.5f);
    assert(recover() && playing() && current.retried);
    LONG db = 0, pan = 0;
    assert(SUCCEEDED(voice->GetVolume(&db)) && db == -602);
    assert(SUCCEEDED(voice->GetPan(&pan)) && pan == -602);
    assert(!recover() && !playing() && !device);
    reset();
    std::puts("DirectSound OK: global focus, advancing cursor, lost buffer recovery (silent)");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    static_assert(bufferFlags & DSBCAPS_GLOBALFOCUS);
    assert(attenuation(0)==-10000 && attenuation(1)==0 && attenuation(.5f)==-602);
    assert(balance(1)==10000 && balance(-1)==-10000 && balance(0)==0 && balance(.5f)==602);
    // Run from source root. Optional extra paths exercise local codecs (e.g. MP3).
    auto startup = fs::absolute(fs::path(__FILE__).parent_path() / ".." / "art" / "startup.wav").lexically_normal();
    assert(load(startup.native()) && ready());
    for (int v = 0; v <= 5; ++v) {
        const auto out = render(clip, .5f, .3f, v);
        assert(std::any_of(out.begin(), out.end(), [](short x) { return x != 0; }));
    }
    for (int i = 1; i < argc; ++i) {
        if (!wcscmp(argv[i], L"--silent-device")) {
            silentDevice();
            continue;
        }
        const auto input = fs::absolute(argv[i]).lexically_normal();
        assert(load(input.native()) && ready());
        std::printf("Optional clip %d: %zu frames at %lu Hz (%s)\n", i, clip.size(), rate, status());
    }
    reset();
    const auto temp = fs::temp_directory_path() / (L"mango-audio-" + std::to_wstring(GetCurrentProcessId()));
    assert(fs::create_directory(temp));
    const auto path = temp / L"voix-\u00e9.WAV";
    assert(!playing() && !ready() && !play(1, 0, 0));
    assert(!load(L"relative.wav") && !load(L"https://invalid/file.wav") && !load(L"\\\\host\\share\\a.wav"));
    assert(FAILED(result()));
    wave(path, rate, 1, 1);
    assert(load(path.native()) && ready() && clip.size() == rate);
    assert(result() == S_OK && !std::strcmp(status(), "PCM WAV"));
    wave(path, rate, 1, 1, true);
    Samples decoded;
    assert(pcmWave(path.native(), decoded) && decoded == clip);
    fs::resize_file(path, fs::file_size(path) - 1);
    assert(!pcmWave(path.native(), decoded));
    auto natural = render(clip, 1, 0, 0);
    assert(natural.size() == 2 * rate && natural.front() == 0 && natural.back() == 0);
    assert(natural[500] == 12000 && natural[501] == 12000 && natural[rate + 500] == 0);
    auto left = render(clip, .5f, -1, 0);
    auto right = render(clip, 2, 2, 0);
    assert(left[500] == 6000 && left[501] == 0 && right[500] == 0 && right[501] == 12000);
    assert(render(clip, 1, 0, -1) == natural && render(clip, 1, 0, 6) == natural);
    assert(!play(0, 0, 1) && !play(1, std::numeric_limits<float>::quiet_NaN(), 1));

    std::set<size_t> lengths;
    for (int v = 0; v <= 5; ++v) {
        const auto out = render(clip, 1, 0, v);
        assert(out.size() > rate && out.size() <= 4 * rate && out.size() % 2 == 0);
        lengths.insert(out.size());
        const auto half = std::find(out.begin() + 256, out.end(), 0) - out.begin();
        if (v == 1) assert(2 * size_t(half) > out.size());
        if (v == 2) assert(2 * size_t(half) < out.size());
        if (v == 3) assert(out.size() < natural.size());
        if (v == 4) assert(out.size() > natural.size());
    }
    assert(lengths.size() == 6);
    stop();
    assert(ready() && !playing());
    wave(path, 44100, 2, 1);
    assert(load(path.native()) && clip.size() > rate - 100 && clip.size() < rate + 100);
    assert(!std::strcmp(status(), "Media Foundation"));
    wave(path, rate, 1, 13);
    assert(load(path.native()) && clip.size() == limit);
    std::ofstream(path, std::ios::binary) << "bad file";
    assert(!load(path.native()) && !ready());
    fs::resize_file(path, 16 * 1024 * 1024 + 1);
    assert(!localFile(path.native()));
    reset();
    reset();
    assert(!ready());
    fs::remove(path);
    fs::remove(temp);
    std::puts("Nextbot audio OK: PCM decode, downmix, limits, six contours, gain, pan, reset (silent)");
}
