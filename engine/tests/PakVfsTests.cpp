#include "thengine/AudioSystem.h"
#include "thengine/Sound.h"
#include "thengine/nlohmann/json.hpp"
#include "thengine/vfs/PakFormat.h"
#include "thengine/vfs/PakWriter.h"
#include "thengine/vfs/VirtualFileSystem.h"

#define STB_TRUETYPE_IMPLEMENTATION
#include "graphics/FontAtlas.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace thengine;
using namespace thengine::vfs;

namespace {

int g_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "FAIL [" << __LINE__ << "]: " << (msg) << "\n";       \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

std::vector<uint8_t> readFileRaw(const fs::path& p) {
    std::ifstream in(p, std::ios::binary | std::ios::ate);
    if (!in.is_open()) return {};
    const auto sz = static_cast<std::size_t>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf(sz);
    if (sz > 0) in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(sz));
    return buf;
}

void writeFileRaw(const fs::path& p, const std::vector<uint8_t>& data) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!data.empty()) {
        out.write(reinterpret_cast<const char*>(data.data()),
                  static_cast<std::streamsize>(data.size()));
    }
}

void writeTextFile(const fs::path& p, const std::string& text) {
    std::vector<uint8_t> b(text.begin(), text.end());
    writeFileRaw(p, b);
}

/** Generate a valid 16-bit stereo 48 kHz PCM WAV (sine wave). */
std::vector<uint8_t> makeSyntheticWav(double durationSeconds, double freqHz = 440.0) {
    constexpr uint32_t kSampleRate = 48000;
    constexpr uint16_t kChannels = 2;
    constexpr uint16_t kBitsPerSample = 16;
    const uint32_t numFrames = static_cast<uint32_t>(durationSeconds * kSampleRate);
    const uint32_t dataBytes = numFrames * kChannels * (kBitsPerSample / 8);
    const uint32_t riffSize = 36 + dataBytes;

    std::vector<uint8_t> out;
    out.reserve(44 + dataBytes);
    auto pushStr = [&](const char* s) { out.insert(out.end(), s, s + 4); };
    auto pushU16 = [&](uint16_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    };
    auto pushU32 = [&](uint32_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    };

    pushStr("RIFF");
    pushU32(riffSize);
    pushStr("WAVE");
    pushStr("fmt ");
    pushU32(16);
    pushU16(1); // PCM
    pushU16(kChannels);
    pushU32(kSampleRate);
    pushU32(kSampleRate * kChannels * (kBitsPerSample / 8));
    pushU16(kChannels * (kBitsPerSample / 8));
    pushU16(kBitsPerSample);
    pushStr("data");
    pushU32(dataBytes);

    constexpr double kTwoPi = 6.28318530717958647692;
    for (uint32_t i = 0; i < numFrames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(kSampleRate);
        const auto sample = static_cast<int16_t>(std::sin(kTwoPi * freqHz * t) * 16000.0);
        for (uint16_t ch = 0; ch < kChannels; ++ch) {
            pushU16(static_cast<uint16_t>(sample));
        }
    }
    return out;
}

void testPathNormalization() {
    auto p1 = normalizeVirtualPath("assets\\shaders//basic.vert.spv");
    CHECK(p1.has_value() && *p1 == "assets/shaders/basic.vert.spv",
          "normalize backslashes and duplicate slashes");

    auto p2 = normalizeVirtualPath("./assets/Primitives/pixel_1x1.png");
    CHECK(p2.has_value() && *p2 == "assets/Primitives/pixel_1x1.png",
          "preserve case and strip leading ./");

    CHECK(!normalizeVirtualPath("").has_value(), "reject empty path");
    CHECK(!normalizeVirtualPath("../secret.txt").has_value(), "reject leading ..");
    CHECK(!normalizeVirtualPath("assets/../../etc/passwd").has_value(), "reject nested ..");
    CHECK(!normalizeVirtualPath("/etc/passwd").has_value(), "reject leading slash");
    CHECK(!normalizeVirtualPath("\\windows\\system32").has_value(), "reject leading backslash");
    CHECK(!normalizeVirtualPath("C:\\foo\\bar.png").has_value(), "reject Windows drive");
    CHECK(!normalizeVirtualPath("assets/dir/").has_value(), "reject trailing slash for file");
    std::string withNul = "assets/foo";
    withNul.push_back('\0');
    withNul += "bar";
    CHECK(!normalizeVirtualPath(withNul).has_value(), "reject NUL byte");
}

void testSingleEntryReadDoesNotReadWholePak(const fs::path& tmpDir) {
    PakWriter writer;
    std::string err;

    // Add 8 large payloads (256 KiB each = 2 MiB total) + 1 tiny payload.
    for (int i = 0; i < 8; ++i) {
        std::vector<uint8_t> big(256 * 1024);
        for (std::size_t j = 0; j < big.size(); ++j) {
            big[j] = static_cast<uint8_t>((i * 31 + j * 17) & 0xFF);
        }
        CHECK(writer.addMemory("assets/big/blob_" + std::to_string(i) + ".bin",
                               std::move(big), CompressionPolicy::None, false, &err),
              "add large blob: " + err);
    }
    const std::string tinyText = "hello single-entry read!";
    CHECK(writer.addMemory("assets/data/tiny.txt",
                           std::vector<uint8_t>(tinyText.begin(), tinyText.end()),
                           CompressionPolicy::None, false, &err),
          "add tiny entry");

    const fs::path pakPath = tmpDir / "single_read.pak";
    CHECK(writer.writeToFile(pakPath.string(), {}, nullptr, &err), "write single_read.pak: " + err);

    VirtualFileSystem vfs;
    vfs.setMode(MountMode::PakOnly);
    auto mres = vfs.mountPak(pakPath.string());
    CHECK(mres.ok && mres.entryCount == 9, "mount single_read.pak: " + mres.error);

    vfs.resetReadStats();
    std::string got;
    CHECK(vfs.readText("assets/data/tiny.txt", got, &err), "read tiny.txt: " + err);
    CHECK(got == tinyText, "tiny.txt content matches");

    const ReadStats stats = vfs.getReadStats();
    CHECK(stats.diskBytesRead == tinyText.size(),
          "only tiny entry bytes read from disk (got " + std::to_string(stats.diskBytesRead) + ")");
}

void testCorruptionAndErrorHandling(const fs::path& tmpDir) {
    VirtualFileSystem vfs;
    vfs.setMode(MountMode::PakOnly);

    // 1. Missing file
    auto rMissing = vfs.mountPak((tmpDir / "does_not_exist.pak").string());
    CHECK(!rMissing.ok && !rMissing.error.empty(), "missing pak returns error");

    // 2. Truncated header
    const fs::path truncHdr = tmpDir / "trunc_hdr.pak";
    writeFileRaw(truncHdr, {'T', 'H', 'P', 'K', 1, 0, 0, 0});
    CHECK(!vfs.mountPak(truncHdr.string()).ok, "truncated header rejected");

    // Create a valid reference PAK first
    PakWriter writer;
    std::string err;
    std::string sampleData(4096, 'A');
    CHECK(writer.addMemory("assets/data/sample.txt",
                           std::vector<uint8_t>(sampleData.begin(), sampleData.end()),
                           CompressionPolicy::Zstd, false, &err),
          "add sample.txt");
    // Duplicate path rejected when allowOverride == false
    CHECK(!writer.addMemory("assets/data/sample.txt", {1, 2, 3}, CompressionPolicy::None, false, &err),
          "duplicate path rejected by PakWriter");

    const fs::path validPak = tmpDir / "valid.pak";
    CHECK(writer.writeToFile(validPak.string(), {}, nullptr, &err), "write valid.pak");
    CHECK(VirtualFileSystem::verifyPakFile(validPak.string(), &err), "verify valid.pak: " + err);

    const auto validBytes = readFileRaw(validPak);

    // 3. Bad magic
    {
        auto bad = validBytes;
        bad[0] = 'X';
        const fs::path p = tmpDir / "bad_magic.pak";
        writeFileRaw(p, bad);
        CHECK(!vfs.mountPak(p.string()).ok, "bad magic rejected");
    }

    // 4. Unsupported version
    {
        auto bad = validBytes;
        bad[4] = 99;
        const fs::path p = tmpDir / "bad_ver.pak";
        writeFileRaw(p, bad);
        CHECK(!vfs.mountPak(p.string()).ok, "unsupported version rejected");
    }

    // 5. Corrupted index byte (CRC32 mismatch)
    {
        auto bad = validBytes;
        bad.back() ^= 0xFF;
        const fs::path p = tmpDir / "bad_index_crc.pak";
        writeFileRaw(p, bad);
        CHECK(!vfs.mountPak(p.string()).ok, "corrupted index CRC rejected");
    }

    // 6. Truncated archive (cuts off end of index)
    {
        auto bad = validBytes;
        bad.resize(validBytes.size() - 10);
        const fs::path p = tmpDir / "truncated_index.pak";
        writeFileRaw(p, bad);
        CHECK(!vfs.mountPak(p.string()).ok, "truncated index rejected");
    }

    // 7. Corrupted payload byte (index valid, payload CRC32 / Zstd fails cleanly on read)
    {
        auto bad = validBytes;
        bad[kPakHeaderSize + 4] ^= 0x55;
        const fs::path p = tmpDir / "bad_payload.pak";
        writeFileRaw(p, bad);
        VirtualFileSystem vfsBad;
        vfsBad.setMode(MountMode::PakOnly);
        auto mr = vfsBad.mountPak(p.string());
        CHECK(mr.ok, "bad_payload header/index still mounts");
        std::vector<uint8_t> out;
        std::string readErr;
        CHECK(!vfsBad.readBytes("assets/data/sample.txt", out, &readErr),
              "corrupted payload fails cleanly on read");
        CHECK(!readErr.empty(), "corrupted payload returns diagnostic error");
        CHECK(!VirtualFileSystem::verifyPakFile(p.string(), &readErr),
              "verifyPakFile catches corrupted payload");
    }
}

// A broken .ogg must fail cleanly, both as a loose file and as a PAK slice.
void testCorruptStreamingAudio(const fs::path& tmpDir) {
    AudioSystem audio;
    if (!audio.initialize()) {
        return;
    }
    const std::vector<uint8_t> garbage(4096, 'x');
    const fs::path loose = tmpDir / "bad.ogg";
    writeFileRaw(loose, garbage);

    auto& vfs = VirtualFileSystem::global();
    vfs.unmountAll();
    vfs.setMode(MountMode::LooseFirst);
    CHECK(!audio.playMusicStream(loose.string()), "broken loose OGG is rejected");

    PakWriter writer;
    std::string err;
    CHECK(writer.addMemory("assets/audio/bad.ogg", garbage, CompressionPolicy::None, false, &err),
          "add bad.ogg: " + err);
    const fs::path pak = tmpDir / "bad_audio.pak";
    CHECK(writer.writeToFile(pak.string(), {}, nullptr, &err), "write bad_audio.pak: " + err);
    vfs.setMode(MountMode::PakOnly);
    CHECK(vfs.mountPak(pak.string()).ok, "mount bad_audio.pak");
    CHECK(!audio.playMusicStream("assets/audio/bad.ogg"), "broken OGG in PAK is rejected");
    CHECK(!audio.isMusicPlaying(), "nothing plays after a rejected stream");

    vfs.unmountAll();
    vfs.setMode(MountMode::LooseFirst);
    audio.shutdown();
}

void testDeterminismAndPriorityOverrides(const fs::path& tmpDir) {
    // Same inputs added in different orders -> byte-for-byte identical PAKs
    PakWriter w1, w2;
    std::string err;
    std::vector<std::pair<std::string, std::string>> items = {
        {"assets/b.txt", "bravo payload repeated repeated repeated"},
        {"assets/a.txt", "alpha payload repeated repeated repeated"},
        {"assets/sub/c.txt", "charlie payload"},
    };

    for (const auto& [k, v] : items) {
        CHECK(w1.addMemory(k, std::vector<uint8_t>(v.begin(), v.end()),
                           CompressionPolicy::Auto, false, &err), "w1 add");
    }
    for (auto it = items.rbegin(); it != items.rend(); ++it) {
        CHECK(w2.addMemory(it->first, std::vector<uint8_t>(it->second.begin(), it->second.end()),
                           CompressionPolicy::Auto, false, &err), "w2 add");
    }

    const fs::path pak1 = tmpDir / "det1.pak";
    const fs::path pak2 = tmpDir / "det2.pak";
    CHECK(w1.writeToFile(pak1.string(), {}, nullptr, &err), "write det1.pak");
    CHECK(w2.writeToFile(pak2.string(), {}, nullptr, &err), "write det2.pak");
    CHECK(readFileRaw(pak1) == readFileRaw(pak2),
          "identical inputs in different order produce byte-for-byte identical PAK");

    // Overlapping paths across two PAKs: higher priority wins
    PakWriter wPatch;
    const std::string patched = "patched alpha!";
    CHECK(wPatch.addMemory("assets/a.txt",
                           std::vector<uint8_t>(patched.begin(), patched.end()),
                           CompressionPolicy::Auto, false, &err), "wPatch add");
    const fs::path pakPatch = tmpDir / "patch.pak";
    CHECK(wPatch.writeToFile(pakPatch.string(), {}, nullptr, &err), "write patch.pak");

    VirtualFileSystem vfs;
    vfs.setMode(MountMode::PakOnly);
    CHECK(vfs.mountPak(pak1.string(), 0).ok, "mount base pak");
    CHECK(vfs.mountPak(pakPatch.string(), 10).ok, "mount patch pak");

    std::string text;
    CHECK(vfs.readText("assets/a.txt", text), "read overridden assets/a.txt");
    CHECK(text == patched, "higher priority PAK wins on overlapping path");

    auto listed = vfs.listFiles("assets", true);
    CHECK(listed.size() == 3 &&
              listed[0] == "assets/a.txt" &&
              listed[1] == "assets/b.txt" &&
              listed[2] == "assets/sub/c.txt",
          "listFiles returns deduplicated sorted virtual paths");
}

void testAllResourceTypesLooseVsPak(const fs::path& tmpDir,
                                    const fs::path& pngPath,
                                    const fs::path& ttfPath,
                                    const fs::path& spvPath,
                                    const fs::path& oggPath) {
    // Stage a clean loose assets/ directory containing every resource type.
    const fs::path looseRoot = tmpDir / "loose_app" / "assets";
    fs::create_directories(looseRoot / "shaders");
    fs::create_directories(looseRoot / "fonts");
    fs::create_directories(looseRoot / "data");
    fs::create_directories(looseRoot / "audio");

    fs::copy_file(pngPath, looseRoot / "player.png", fs::copy_options::overwrite_existing);
    fs::copy_file(ttfPath, looseRoot / "fonts" / "DejaVuSansMono.ttf",
                  fs::copy_options::overwrite_existing);
    fs::copy_file(spvPath, looseRoot / "shaders" / "basic.vert.spv",
                  fs::copy_options::overwrite_existing);
    writeTextFile(looseRoot / "data" / "config.json", R"({"title":"thengine","version":1})");
    writeFileRaw(looseRoot / "audio" / "tone.wav", makeSyntheticWav(1.0, 440.0));
    const bool haveOgg = !oggPath.empty() && fs::is_regular_file(oggPath);
    if (haveOgg) {
        fs::copy_file(oggPath, looseRoot / "audio" / "music.ogg",
                      fs::copy_options::overwrite_existing);
    }

    // Pack into core.pak, graphics.pak, audio.pak
    const fs::path paksDir = tmpDir / "pak_app" / "paks";
    fs::create_directories(paksDir);
    std::string err;

    {
        PakWriter core;
        CHECK(core.addFile("assets/shaders/basic.vert.spv",
                           (looseRoot / "shaders" / "basic.vert.spv").string(),
                           CompressionPolicy::Auto, false, &err), "core add spv");
        CHECK(core.addFile("assets/fonts/DejaVuSansMono.ttf",
                           (looseRoot / "fonts" / "DejaVuSansMono.ttf").string(),
                           CompressionPolicy::Auto, false, &err), "core add ttf");
        CHECK(core.addFile("assets/data/config.json",
                           (looseRoot / "data" / "config.json").string(),
                           CompressionPolicy::Auto, false, &err), "core add json");
        PakWriteStats coreStats{};
        CHECK(core.writeToFile((paksDir / "core.pak").string(), {}, &coreStats, &err),
              "write core.pak: " + err);
        if (isZstdSupported()) {
            CHECK(coreStats.compressedEntries >= 2, "core.pak uses Zstd compression");
        }
    }
    {
        PakWriter gfx;
        CHECK(gfx.addFile("assets/player.png", (looseRoot / "player.png").string(),
                          CompressionPolicy::Auto, false, &err), "gfx add png");
        CHECK(gfx.writeToFile((paksDir / "graphics.pak").string(), {}, nullptr, &err),
              "write graphics.pak: " + err);
    }
    {
        PakWriter aud;
        CHECK(aud.addFile("assets/audio/tone.wav", (looseRoot / "audio" / "tone.wav").string(),
                          CompressionPolicy::Auto, false, &err), "aud add wav");
        if (haveOgg) {
            CHECK(aud.addFile("assets/audio/music.ogg",
                              (looseRoot / "audio" / "music.ogg").string(),
                              CompressionPolicy::Auto, false, &err), "aud add ogg");
        }
        PakWriteStats audStats{};
        CHECK(aud.writeToFile((paksDir / "audio.pak").string(), {}, &audStats, &err),
              "write audio.pak: " + err);
        CHECK(audStats.compressedEntries == 0,
              "audio.pak keeps streaming audio uncompressed (Stored)");
    }

    struct LoadedResults {
        int imgW = 0, imgH = 0;
        std::vector<uint8_t> imgPixels;
        std::vector<uint8_t> fontAtlasPixels;
        std::vector<uint8_t> shaderBytes;
        std::string jsonTitle;
        bool wavSoundValid = false;
        bool oggSoundValid = false;
        double streamDuration = 0.0;
        double streamPosAfterSeek = 0.0;
        std::vector<uint8_t> wavSliceAtMid;
    };

    auto runSuite = [&](bool usePak) -> LoadedResults {
        LoadedResults r{};
        auto& vfs = VirtualFileSystem::global();
        vfs.unmountAll();
        if (usePak) {
            vfs.setMode(MountMode::PakOnly);
            std::vector<std::string> errs;
            const std::size_t mounted = vfs.mountPaksInDirectory(paksDir.string(), 0, &errs);
            CHECK(mounted == 3 && errs.empty(), "mounted 3 PAKs in PakOnly mode");
        } else {
            vfs.setMode(MountMode::LooseOnly);
            CHECK(vfs.mountDirectory("assets", looseRoot.string()).ok, "mounted loose assets");
        }

        // 1. Image (PNG)
        {
            std::vector<uint8_t> pngBytes;
            CHECK(vfs.readBytes("assets/player.png", pngBytes), "read assets/player.png");
            SDL_IOStream* io = SDL_IOFromConstMem(pngBytes.data(), pngBytes.size());
            SDL_Surface* surf = io ? IMG_Load_IO(io, true) : nullptr;
            CHECK(surf != nullptr, "decode PNG from VFS");
            if (surf) {
                SDL_Surface* rgba = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_RGBA32);
                SDL_DestroySurface(surf);
                if (rgba) {
                    r.imgW = rgba->w;
                    r.imgH = rgba->h;
                    const auto* p = static_cast<const uint8_t*>(rgba->pixels);
                    r.imgPixels.assign(p, p + static_cast<std::size_t>(rgba->pitch * rgba->h));
                    SDL_DestroySurface(rgba);
                }
            }
        }

        // 2. Font (TTF)
        {
            std::vector<uint8_t> ttfBytes;
            CHECK(vfs.readBytes("assets/fonts/DejaVuSansMono.ttf", ttfBytes), "read TTF");
            detail::FontAtlas atlas(512, 512);
            CHECK(atlas.pack(ttfBytes.data(), 24.0f), "pack FontAtlas from VFS TTF");
            r.fontAtlasPixels = atlas.pixels;
        }

        // 3. Shader binary (.spv)
        {
            CHECK(vfs.readBytes("assets/shaders/basic.vert.spv", r.shaderBytes), "read SPV");
            CHECK(r.shaderBytes.size() >= 4, "SPV non-empty");
            const uint32_t magic = static_cast<uint32_t>(r.shaderBytes[0]) |
                                   (static_cast<uint32_t>(r.shaderBytes[1]) << 8u) |
                                   (static_cast<uint32_t>(r.shaderBytes[2]) << 16u) |
                                   (static_cast<uint32_t>(r.shaderBytes[3]) << 24u);
            CHECK(magic == 0x07230203u, "valid SPIR-V magic");
        }

        // 4. JSON data
        {
            std::string jsonText;
            CHECK(vfs.readText("assets/data/config.json", jsonText), "read config.json");
            auto parsed = nlohmann::json::parse(jsonText);
            r.jsonTitle = parsed.at("title").get<std::string>();
        }

        // 5. Sound SFX (WAV & OGG)
        {
            Sound wavSfx;
            r.wavSoundValid = wavSfx.load("assets/audio/tone.wav") && wavSfx.isValid();
            CHECK(r.wavSoundValid, "Sound::load WAV via VFS");
            if (haveOgg) {
                Sound oggSfx;
                r.oggSoundValid = oggSfx.load("assets/audio/music.ogg") && oggSfx.isValid();
                CHECK(r.oggSoundValid, "Sound::load OGG via VFS");
            }
        }

        // 6. Direct stream seek check on WAV
        {
            auto s = vfs.openStream("assets/audio/tone.wav");
            CHECK(s && s->isValid() && s->getPhysicalSlice().has_value(),
                  "WAV opens as direct O(1) physical slice stream");
            if (s && s->isValid()) {
                CHECK(s->seek(44 + 48000 * 2, SeekOrigin::Begin), "seek to 0.5s in WAV stream");
                r.wavSliceAtMid.resize(256);
                CHECK(s->read(r.wavSliceAtMid.data(), r.wavSliceAtMid.size()) == 256,
                      "read 256 bytes at WAV mid-stream");
            }
        }

        // 7. AudioSystem music streaming & seeking (WAV + OGG)
        {
            AudioSystem audio;
            if (audio.initialize()) {
                const std::string track =
                    haveOgg ? "assets/audio/music.ogg" : "assets/audio/tone.wav";
                CHECK(audio.playMusicStream(track, true, 0.5f),
                      "AudioSystem::playMusicStream(" + track + ")");
                CHECK(audio.isMusicPlaying() && audio.isMusicStreaming(),
                      "AudioSystem reports streaming active");
                r.streamDuration = audio.getMusicDurationSeconds();
                CHECK(r.streamDuration > 0.5, "stream duration > 0.5s");
                CHECK(audio.seekMusic(0.5), "AudioSystem::seekMusic(0.5)");
                r.streamPosAfterSeek = audio.getMusicPositionSeconds();
                CHECK(r.streamPosAfterSeek >= 0.45, "music position advanced after seek");
                CHECK(audio.seekMusic(0.1), "AudioSystem::seekMusic(0.1) backward seek");
                audio.update(0.02f);
                audio.stopMusic();
                CHECK(!audio.isMusicPlaying(), "stopMusic stops streaming");
                audio.shutdown();
            }
        }

        vfs.unmountAll();
        return r;
    };

    const LoadedResults loose = runSuite(false);
    const LoadedResults pak = runSuite(true);

    CHECK(loose.imgW > 0 && loose.imgW == pak.imgW && loose.imgH == pak.imgH &&
              loose.imgPixels == pak.imgPixels,
          "PNG decoded identically from loose and PAK");
    CHECK(!loose.fontAtlasPixels.empty() && loose.fontAtlasPixels == pak.fontAtlasPixels,
          "TTF FontAtlas identical from loose and PAK");
    CHECK(!loose.shaderBytes.empty() && loose.shaderBytes == pak.shaderBytes,
          "SPV shader bytes identical from loose and PAK");
    CHECK(loose.jsonTitle == "thengine" && loose.jsonTitle == pak.jsonTitle,
          "JSON data identical from loose and PAK");
    CHECK(loose.wavSoundValid && pak.wavSoundValid, "WAV SFX valid in both modes");
    if (haveOgg) {
        CHECK(loose.oggSoundValid && pak.oggSoundValid, "OGG SFX valid in both modes");
    }
    CHECK(!loose.wavSliceAtMid.empty() && loose.wavSliceAtMid == pak.wavSliceAtMid,
          "WAV stream seek bytes identical from loose and PAK");
    CHECK(std::abs(loose.streamDuration - pak.streamDuration) < 0.05,
          "stream duration matches between loose and PAK");
}

void testAssetPackerCliAndDemoProfile(const fs::path& tmpDir, const fs::path& packerExe) {
    if (packerExe.empty() || !fs::is_regular_file(packerExe)) {
        std::cout << "Skipping AssetPacker CLI test (executable not provided)\n";
        return;
    }

    const fs::path projDir = tmpDir / "cli_proj";
    const fs::path assetsDir = projDir / "assets";
    writeTextFile(assetsDir / "data" / "shared.json", R"({"mode":"shared"})");
    writeTextFile(assetsDir / "full_only" / "chapter2.json", R"({"secret":"full_only"})");
    writeTextFile(assetsDir / "editor_source.xcf", "should be excluded globally");
    writeTextFile(projDir / "LICENSE.txt", "MIT License");

    const std::string manifest = R"({
  "version": 1,
  "default_compression": "auto",
  "zstd_level": 6,
  "sources": [
    { "root": "assets", "prefix": "assets", "allow_override": false }
  ],
  "global_exclude": ["**/*.xcf"],
  "licenses": [
    { "src": "LICENSE.txt", "dst": "GAME-LICENSE.txt" }
  ],
  "profiles": {
    "full": { "exclude": [] },
    "demo": { "exclude": ["assets/full_only/**"] }
  },
  "packs": [
    { "name": "core.pak", "compression": "auto", "include": ["assets/**"] }
  ]
})";
    const fs::path manifestPath = projDir / "manifest.json";
    writeTextFile(manifestPath, manifest);

    const fs::path fullOut1 = tmpDir / "cli_out_full1";
    const fs::path fullOut2 = tmpDir / "cli_out_full2";
    const fs::path demoOut = tmpDir / "cli_out_demo";
    const fs::path licOut = tmpDir / "cli_licenses";

    auto runCmd = [](const std::string& cmd) -> int { return std::system(cmd.c_str()); };

    const std::string q = "\"";
    CHECK(runCmd(q + packerExe.string() + q + " --manifest " + q + manifestPath.string() + q +
                 " --profile full --output-dir " + q + fullOut1.string() + q +
                 " --licenses-dir " + q + licOut.string() + q) == 0,
          "AssetPacker full run 1 succeeded");
    CHECK(runCmd(q + packerExe.string() + q + " --manifest " + q + manifestPath.string() + q +
                 " --profile full --output-dir " + q + fullOut2.string() + q) == 0,
          "AssetPacker full run 2 succeeded");
    CHECK(runCmd(q + packerExe.string() + q + " --manifest " + q + manifestPath.string() + q +
                 " --profile demo --output-dir " + q + demoOut.string() + q) == 0,
          "AssetPacker demo run succeeded");

    // Reproducibility check
    CHECK(readFileRaw(fullOut1 / "core.pak") == readFileRaw(fullOut2 / "core.pak"),
          "AssetPacker CLI produces byte-for-byte reproducible PAK");

    // Verify subcommand check
    CHECK(runCmd(q + packerExe.string() + q + " --verify " + q +
                 (fullOut1 / "core.pak").string() + q) == 0,
          "AssetPacker --verify passes on valid PAK");

    // License copied and readable
    CHECK(fs::is_regular_file(licOut / "GAME-LICENSE.txt"),
          "AssetPacker copied readable license file");

    // Full vs Demo exclusion check
    VirtualFileSystem vfsFull;
    vfsFull.setMode(MountMode::PakOnly);
    CHECK(vfsFull.mountPak((fullOut1 / "core.pak").string()).ok, "mount full core.pak");
    CHECK(vfsFull.exists("assets/data/shared.json"), "full contains shared.json");
    CHECK(vfsFull.exists("assets/full_only/chapter2.json"), "full contains full_only asset");
    CHECK(!vfsFull.exists("assets/editor_source.xcf"), "full excludes .xcf");

    VirtualFileSystem vfsDemo;
    vfsDemo.setMode(MountMode::PakOnly);
    CHECK(vfsDemo.mountPak((demoOut / "core.pak").string()).ok, "mount demo core.pak");
    CHECK(vfsDemo.exists("assets/data/shared.json"), "demo contains shared.json");
    CHECK(!vfsDemo.exists("assets/full_only/chapter2.json"),
          "demo strictly excludes full_only assets");
    CHECK(!vfsDemo.exists("assets/editor_source.xcf"), "demo excludes .xcf");
}

} // namespace

// Packs left over from an earlier run are removed; a file in no pack is an error.
void testPackerStaleAndUnmatched(const fs::path& tmpDir, const fs::path& packerExe) {
    if (packerExe.empty()) {
        return;
    }
    const fs::path dir = tmpDir / "stale";
    const fs::path out = dir / "out";
    writeTextFile(dir / "assets/data/a.json", "{}");
    writeTextFile(dir / "assets/extra/b.txt", "extra");
    const auto pack = [&](const std::string& packs) {
        writeTextFile(dir / "m.json",
                      R"({"sources":[{"root":"assets","prefix":"assets"}],"packs":[)" + packs +
                          "]}");
        const std::string q = "\"";
        std::string cmd = q + packerExe.string() + q + " --manifest " + q +
                          (dir / "m.json").string() + q + " --output-dir " + q + out.string() + q;
#ifdef _WIN32
        cmd = q + cmd + q;
#endif
        return std::system(cmd.c_str()) == 0;
    };
    const std::string data = R"({"name":"data.pak","include":["assets/data/**"]})";
    const std::string extra = R"({"name":"extra.pak","include":["assets/extra/**"]})";

    CHECK(pack(data + "," + extra), "pack two packs");
    CHECK(fs::exists(out / "extra.pak"), "extra.pak written");
    writeFileRaw(out / "dlc.pak", {1, 2, 3});

    CHECK(!pack(data), "a file in no pack fails the run");

    fs::remove_all(dir / "assets/extra");
    CHECK(pack(data), "pack without the extra pack");
    CHECK(!fs::exists(out / "extra.pak"), "stale extra.pak removed");
    CHECK(fs::exists(out / "data.pak"), "data.pak kept");
    CHECK(fs::exists(out / "dlc.pak"), "a pack the manifest never wrote is kept");

    // "@thengine" stands for the directory given with --thengine-dir.
    writeTextFile(dir / "engine/engine/assets/shaders/x.spv", "spv");
    writeTextFile(dir / "t.json",
                  R"({"sources":[{"root":"@thengine/engine/assets","prefix":"assets"}],)"
                  R"("packs":[{"name":"core.pak","include":["assets/**"]}]})");
    const std::string q = "\"";
    std::string cmd = q + packerExe.string() + q + " --manifest " + q +
                      (dir / "t.json").string() + q + " --output-dir " + q + out.string() + q;
    const std::string withDir = cmd + " --thengine-dir " + q + (dir / "engine").string() + q;
#ifdef _WIN32
    CHECK(std::system((q + cmd + q).c_str()) != 0, "@thengine without --thengine-dir fails");
    CHECK(std::system((q + withDir + q).c_str()) == 0, "@thengine resolves");
#else
    CHECK(std::system(cmd.c_str()) != 0, "@thengine without --thengine-dir fails");
    CHECK(std::system(withDir.c_str()) == 0, "@thengine resolves");
#endif
}

/** Generate a valid 24-bit stereo 48 kHz PCM WAV, optionally using WAVE_FORMAT_EXTENSIBLE. */
std::vector<uint8_t> makeSyntheticWav24(double durationSeconds, bool extensible) {
    constexpr uint32_t kSampleRate = 48000;
    constexpr uint16_t kChannels = 2;
    constexpr uint16_t kBitsPerSample = 24;
    constexpr uint16_t kBlockAlign = kChannels * (kBitsPerSample / 8);
    const uint32_t numFrames = static_cast<uint32_t>(durationSeconds * kSampleRate);
    const uint32_t dataBytes = numFrames * kBlockAlign;
    const uint32_t fmtSize = extensible ? 40u : 16u;
    const uint32_t riffSize = 4u + (8u + fmtSize) + (8u + dataBytes);

    std::vector<uint8_t> out;
    out.reserve(12 + 8 + fmtSize + 8 + dataBytes);
    auto pushStr = [&](const char* s) { out.insert(out.end(), s, s + 4); };
    auto pushU16 = [&](uint16_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    };
    auto pushU32 = [&](uint32_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    };

    pushStr("RIFF");
    pushU32(riffSize);
    pushStr("WAVE");
    pushStr("fmt ");
    pushU32(fmtSize);
    pushU16(extensible ? 0xFFFEu : 1u);
    pushU16(kChannels);
    pushU32(kSampleRate);
    pushU32(kSampleRate * kBlockAlign);
    pushU16(kBlockAlign);
    pushU16(kBitsPerSample);
    if (extensible) {
        pushU16(22);             // cbSize
        pushU16(kBitsPerSample); // wValidBitsPerSample
        pushU32(0x3u);           // dwChannelMask (FL | FR)
        // KSDATAFORMAT_SUBTYPE_PCM
        pushU32(1u);
        static constexpr uint8_t kTail[12] = {
            0x00, 0x00, 0x10, 0x00, 0x80, 0x00,
            0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71
        };
        out.insert(out.end(), kTail, kTail + 12);
    }
    pushStr("data");
    pushU32(dataBytes);

    constexpr double kTwoPi = 6.28318530717958647692;
    for (uint32_t i = 0; i < numFrames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(kSampleRate);
        const int32_t sample = static_cast<int32_t>(std::sin(kTwoPi * 330.0 * t) * 4000000.0);
        for (uint16_t ch = 0; ch < kChannels; ++ch) {
            out.push_back(static_cast<uint8_t>(sample & 0xFF));
            out.push_back(static_cast<uint8_t>((sample >> 8) & 0xFF));
            out.push_back(static_cast<uint8_t>((sample >> 16) & 0xFF));
        }
    }
    return out;
}

void testRequiredPaksAndExtendedWavStreaming(const fs::path& tmpDir) {
    const fs::path paksDir = tmpDir / "req_paks";
    fs::create_directories(paksDir);
    std::string err;

    PakWriter wCore;
    CHECK(wCore.addMemory("assets/audio/pcm24.wav", makeSyntheticWav24(1.0, false),
                          CompressionPolicy::None, false, &err), "add pcm24.wav");
    CHECK(wCore.addMemory("assets/audio/ext24.wav", makeSyntheticWav24(1.0, true),
                          CompressionPolicy::None, false, &err), "add ext24.wav");
    CHECK(wCore.writeToFile((paksDir / "core.pak").string(), {}, nullptr, &err),
          "write req core.pak");

    auto& vfs = VirtualFileSystem::global();
    vfs.unmountAll();
    vfs.setMode(MountMode::PakOnly);

    // mountRequiredPaks fails cleanly when a required pack is missing
    std::vector<std::string> errs;
    CHECK(!vfs.mountRequiredPaks(paksDir.string(), {"core.pak", "missing.pak"}, 0, &errs),
          "mountRequiredPaks fails when missing.pak is absent");
    CHECK(errs.size() == 1 && !errs[0].empty(), "mountRequiredPaks reports missing pack error");

    vfs.unmountAll();
    errs.clear();
    CHECK(vfs.mountRequiredPaks(paksDir.string(), {"core.pak"}, 0, &errs) && errs.empty(),
          "mountRequiredPaks succeeds when all required packs exist");

    // Stream & seek 24-bit PCM WAV and WAVE_FORMAT_EXTENSIBLE WAV
    AudioSystem audio;
    if (audio.initialize()) {
        for (const char* track : {"assets/audio/pcm24.wav", "assets/audio/ext24.wav"}) {
            CHECK(audio.playMusicStream(track, true, 0.5f),
                  std::string("playMusicStream ") + track);
            CHECK(audio.isMusicStreaming() && audio.getMusicDurationSeconds() > 0.9,
                  std::string("duration valid for ") + track);
            CHECK(audio.seekMusic(0.5), std::string("seekMusic(0.5) ") + track);
            CHECK(audio.getMusicPositionSeconds() >= 0.45,
                  std::string("position updated for ") + track);
            audio.update(0.02f);
            audio.stopMusic();
        }
        audio.shutdown();
    }
    vfs.unmountAll();
}

void testPackerInvalidInputs(const fs::path& tmpDir, const fs::path& packerExe) {
    if (packerExe.empty() || !fs::is_regular_file(packerExe)) {
        return;
    }
    const fs::path dir = tmpDir / "bad_cli";
    fs::create_directories(dir / "in");
    writeTextFile(dir / "in/a.txt", "hello");
    writeTextFile(dir / "bad_type.json",
                  R"({"sources":[{"root":"in","prefix":"assets"}],"zstd_level":"six","packs":[]})");

    const std::string q = "\"";
    auto runCmd = [&](std::string cmd) -> int {
#ifdef _WIN32
        cmd = q + cmd + q;
#endif
        return std::system(cmd.c_str());
    };

    // Non-numeric --level must fail cleanly with non-zero exit (not SIGABRT/134)
    const int rcBadLvl = runCmd(q + packerExe.string() + q + " --input " + q +
                                (dir / "in").string() + q + " --output " + q +
                                (dir / "out.pak").string() + q + " --level abc");
    CHECK(rcBadLvl != 0, "--level abc fails cleanly");

    const int rcRangeLvl = runCmd(q + packerExe.string() + q + " --input " + q +
                                  (dir / "in").string() + q + " --output " + q +
                                  (dir / "out.pak").string() + q + " --level 99");
    CHECK(rcRangeLvl != 0, "--level 99 out of range fails cleanly");

    // Wrong JSON type in manifest must fail cleanly (not uncaught exception)
    const int rcBadJson = runCmd(q + packerExe.string() + q + " --manifest " + q +
                                 (dir / "bad_type.json").string() + q + " --output-dir " + q +
                                 (dir / "out_dir").string() + q);
    CHECK(rcBadJson != 0, "wrong JSON type in manifest fails cleanly");
}

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: " << argv[0]
                  << " <png_path> <ttf_path> <spv_path> [ogg_path] [asset_packer_exe]\n";
        return 2;
    }

    const fs::path pngPath = argv[1];
    const fs::path ttfPath = argv[2];
    const fs::path spvPath = argv[3];
    const fs::path oggPath = (argc >= 5) ? fs::path(argv[4]) : fs::path{};
    const fs::path packerExe = (argc >= 6) ? fs::path(argv[5]) : fs::path{};

    const fs::path tmpDir = fs::temp_directory_path() / "thengine_pak_vfs_tests_tmp";
    std::error_code ec;
    fs::remove_all(tmpDir, ec);
    fs::create_directories(tmpDir, ec);

    testPathNormalization();
    testSingleEntryReadDoesNotReadWholePak(tmpDir);
    testCorruptionAndErrorHandling(tmpDir);
    testCorruptStreamingAudio(tmpDir);
    testDeterminismAndPriorityOverrides(tmpDir);
    testAllResourceTypesLooseVsPak(tmpDir, pngPath, ttfPath, spvPath, oggPath);
    testAssetPackerCliAndDemoProfile(tmpDir, packerExe);
    testPackerStaleAndUnmatched(tmpDir, packerExe);
    testRequiredPaksAndExtendedWavStreaming(tmpDir);
    testPackerInvalidInputs(tmpDir, packerExe);

    fs::remove_all(tmpDir, ec);

    if (g_failures > 0) {
        std::cerr << "PakVfsTests FAILED (" << g_failures << " failure(s))\n";
        return 1;
    }
    std::cout << "PakVfsTests PASSED (zstd=" << (isZstdSupported() ? "ON" : "OFF") << ")\n";
    return 0;
}
