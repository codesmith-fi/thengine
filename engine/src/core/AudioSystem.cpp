#include "thengine/AudioSystem.h"
#include "thengine/Sound.h"
#include "core/SoundImpl.h"
#include "vfs/AssetReadHelper.h"
#include "thengine/DebugLogger.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string_view>
#include <vector>

#define STB_VORBIS_HEADER_ONLY
#include "audio/vendored/stb_vorbis.c"

namespace thengine {

namespace {

bool hasExtIgnoreCase(std::string_view path, std::string_view ext) {
    if (path.size() < ext.size()) return false;
    for (std::size_t i = 0; i < ext.size(); ++i) {
        const auto a = static_cast<unsigned char>(path[path.size() - ext.size() + i]);
        const auto b = static_cast<unsigned char>(ext[i]);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return true;
}

uint16_t readU16LE(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8u);
}

uint32_t readU32LE(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8u) |
           (static_cast<uint32_t>(p[2]) << 16u) |
           (static_cast<uint32_t>(p[3]) << 24u);
}

struct StreamingMusicDecoder {
    enum class Kind { None, Ogg, Wav };

    Kind kind = Kind::None;
    SDL_AudioSpec spec{};
    uint64_t totalFrames = 0;
    uint64_t currentFrame = 0;

    // OGG state
    stb_vorbis* vorbis = nullptr;
    std::vector<uint8_t> vorbisMemFallback; // used only if entry was compressed

    // WAV state
    std::unique_ptr<vfs::VirtualFileStream> wavStream;
    uint64_t wavDataOffset = 0;
    uint64_t wavDataSize = 0;
    uint32_t wavBlockAlign = 0;
    bool wavIs24BitPcm = false;

    // Pre-allocated staging buffers (zero-allocation refill inside update()).
    std::vector<int16_t> oggPcmBuffer;
    std::vector<uint8_t> wavByteBuffer;
    std::vector<int32_t> wavS32Buffer;

    ~StreamingMusicDecoder() { close(); }

    void close() {
        if (vorbis) {
            stb_vorbis_close(vorbis);
            vorbis = nullptr;
        }
        vorbisMemFallback.clear();
        wavStream.reset();
        kind = Kind::None;
        totalFrames = 0;
        currentFrame = 0;
        wavDataOffset = 0;
        wavDataSize = 0;
        wavBlockAlign = 0;
        wavIs24BitPcm = false;
        SDL_zero(spec);
    }

    bool open(const std::string& path) {
        close();
        std::string err;
        auto stream = vfs::detail::openAssetStream(path, &err);
        if (!stream || !stream->isValid()) {
            LOG_ERROR() << "AudioSystem: failed to open music stream '" << path
                        << "': " << err;
            return false;
        }

        if (hasExtIgnoreCase(path, ".ogg")) {
            return openOgg(path, std::move(stream));
        }
        if (hasExtIgnoreCase(path, ".wav")) {
            return openWav(path, std::move(stream));
        }
        LOG_ERROR() << "AudioSystem: unsupported streaming audio format: " << path;
        return false;
    }

    bool openOgg(const std::string& path, std::unique_ptr<vfs::VirtualFileStream> stream) {
        int vorbisErr = 0;
        if (auto slice = stream->getPhysicalSlice()) {
            if (slice->length <= static_cast<uint64_t>(std::numeric_limits<unsigned int>::max())) {
                std::FILE* f = vfs::detail::openPhysicalSliceAsCFile(*slice);
                if (f) {
                    // close_on_free=1: stb_vorbis owns f, and closes it also
                    // when opening fails.
                    vorbis = stb_vorbis_open_file_section(
                        f, 1, &vorbisErr, nullptr, static_cast<unsigned int>(slice->length));
                }
            }
        }

        if (!vorbis) {
            // Fallback for compressed PAK entries or >4GiB edge case.
            vorbisMemFallback.resize(static_cast<std::size_t>(stream->size()));
            stream->seek(0, vfs::SeekOrigin::Begin);
            const std::size_t got =
                stream->read(vorbisMemFallback.data(), vorbisMemFallback.size());
            vorbisMemFallback.resize(got);
            vorbis = stb_vorbis_open_memory(
                vorbisMemFallback.data(),
                static_cast<int>(vorbisMemFallback.size()),
                &vorbisErr, nullptr);
            if (!vorbis) {
                LOG_ERROR() << "AudioSystem: stb_vorbis open failed for '" << path
                            << "' (code=" << vorbisErr << ")";
                close();
                return false;
            }
        }

        const stb_vorbis_info info = stb_vorbis_get_info(vorbis);
        if (info.channels <= 0 || info.sample_rate == 0) {
            LOG_ERROR() << "AudioSystem: invalid OGG header in '" << path << "'";
            close();
            return false;
        }

        SDL_zero(spec);
        spec.format = SDL_AUDIO_S16LE;
        spec.channels = static_cast<Uint8>(info.channels);
        spec.freq = static_cast<int>(info.sample_rate);
        totalFrames = stb_vorbis_stream_length_in_samples(vorbis);
        currentFrame = 0;
        kind = Kind::Ogg;

        constexpr std::size_t kChunkFrames = 4096;
        oggPcmBuffer.resize(kChunkFrames * static_cast<std::size_t>(info.channels));
        return true;
    }

    bool openWav(const std::string& path, std::unique_ptr<vfs::VirtualFileStream> stream) {
        uint8_t riff[12]{};
        if (stream->read(riff, 12) != 12 ||
            std::memcmp(riff, "RIFF", 4) != 0 ||
            std::memcmp(riff + 8, "WAVE", 4) != 0) {
            LOG_ERROR() << "AudioSystem: invalid RIFF/WAVE header in '" << path << "'";
            return false;
        }

        bool haveFmt = false;
        bool haveData = false;
        uint16_t audioFormat = 0;
        uint16_t effectiveFormat = 0;
        uint16_t channels = 0;
        uint32_t sampleRate = 0;
        uint16_t bitsPerSample = 0;
        uint16_t blockAlign = 0;

        while (static_cast<uint64_t>(stream->tell()) + 8 <= stream->size()) {
            uint8_t chunkHdr[8]{};
            if (stream->read(chunkHdr, 8) != 8) break;
            const uint32_t chunkSize = readU32LE(chunkHdr + 4);
            const uint64_t chunkDataPos = static_cast<uint64_t>(stream->tell());

            if (std::memcmp(chunkHdr, "fmt ", 4) == 0 && chunkSize >= 16) {
                uint8_t fmt[16]{};
                if (stream->read(fmt, 16) != 16) return false;
                audioFormat = readU16LE(fmt + 0);
                effectiveFormat = audioFormat;
                channels = readU16LE(fmt + 2);
                sampleRate = readU32LE(fmt + 4);
                blockAlign = readU16LE(fmt + 12);
                bitsPerSample = readU16LE(fmt + 14);

                // WAVE_FORMAT_EXTENSIBLE (0xFFFE): inspect 16-byte SubFormat GUID.
                if (audioFormat == 0xFFFEu && chunkSize >= 40) {
                    uint8_t ext[24]{};
                    if (stream->read(ext, 24) != 24) return false;
                    // ext[0..1]=cbSize, ext[2..3]=validBitsPerSample,
                    // ext[4..7]=dwChannelMask, ext[8..23]=SubFormat GUID.
                    static constexpr uint8_t kGuidTail[12] = {
                        0x00, 0x00, 0x10, 0x00, 0x80, 0x00,
                        0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71
                    };
                    if (std::memcmp(ext + 12, kGuidTail, 12) == 0) {
                        const uint32_t subCode = readU32LE(ext + 8);
                        if (subCode == 1u) {
                            effectiveFormat = 1; // KSDATAFORMAT_SUBTYPE_PCM
                        } else if (subCode == 3u) {
                            effectiveFormat = 3; // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT
                        }
                    }
                }
                haveFmt = true;
            } else if (std::memcmp(chunkHdr, "data", 4) == 0) {
                wavDataOffset = chunkDataPos;
                wavDataSize = std::min<uint64_t>(chunkSize, stream->size() - chunkDataPos);
                haveData = true;
                break;
            }

            const uint64_t nextPos = chunkDataPos + chunkSize + (chunkSize & 1u);
            if (!stream->seek(static_cast<int64_t>(nextPos), vfs::SeekOrigin::Begin)) {
                break;
            }
        }

        if (!haveFmt || !haveData || channels == 0 || sampleRate == 0 || blockAlign == 0) {
            LOG_ERROR() << "AudioSystem: incomplete WAV chunks in '" << path << "'";
            return false;
        }

        SDL_AudioFormat fmt = SDL_AUDIO_UNKNOWN;
        bool is24Bit = false;
        if (effectiveFormat == 1 && bitsPerSample == 8) fmt = SDL_AUDIO_U8;
        else if (effectiveFormat == 1 && bitsPerSample == 16) fmt = SDL_AUDIO_S16LE;
        else if (effectiveFormat == 1 && bitsPerSample == 24) {
            fmt = SDL_AUDIO_S32LE;
            is24Bit = true;
        } else if (effectiveFormat == 1 && bitsPerSample == 32) fmt = SDL_AUDIO_S32LE;
        else if (effectiveFormat == 3 && bitsPerSample == 32) fmt = SDL_AUDIO_F32LE;
        else {
            LOG_ERROR() << "AudioSystem: unsupported WAV PCM format (" << audioFormat
                        << ", " << bitsPerSample << "-bit) in '" << path << "'";
            return false;
        }

        if (!stream->seek(static_cast<int64_t>(wavDataOffset), vfs::SeekOrigin::Begin)) {
            return false;
        }

        SDL_zero(spec);
        spec.format = fmt;
        spec.channels = static_cast<Uint8>(channels);
        spec.freq = static_cast<int>(sampleRate);
        wavBlockAlign = blockAlign;
        wavIs24BitPcm = is24Bit;
        totalFrames = wavDataSize / blockAlign;
        currentFrame = 0;
        wavStream = std::move(stream);
        kind = Kind::Wav;

        constexpr std::size_t kChunkFrames = 4096;
        wavByteBuffer.resize(kChunkFrames * wavBlockAlign);
        if (wavIs24BitPcm) {
            wavS32Buffer.resize(kChunkFrames * static_cast<std::size_t>(channels));
        }
        return true;
    }

    bool seekFrame(uint64_t targetFrame) {
        if (kind == Kind::None) return false;
        if (totalFrames > 0) {
            targetFrame = std::min(targetFrame, totalFrames);
        }
        if (kind == Kind::Ogg && vorbis) {
            if (stb_vorbis_seek(vorbis, static_cast<unsigned int>(targetFrame)) == 0) {
                return false;
            }
            currentFrame = targetFrame;
            return true;
        }
        if (kind == Kind::Wav && wavStream) {
            const uint64_t byteOff = wavDataOffset + targetFrame * wavBlockAlign;
            if (!wavStream->seek(static_cast<int64_t>(byteOff), vfs::SeekOrigin::Begin)) {
                return false;
            }
            currentFrame = targetFrame;
            return true;
        }
        return false;
    }

    /** Decode one chunk and push into SDL_AudioStream. Returns bytes pushed (0 = EOF). */
    int decodeAndQueueChunk(SDL_AudioStream* sdlStream) {
        if (!sdlStream || kind == Kind::None) return 0;

        if (kind == Kind::Ogg && vorbis) {
            const int frames = stb_vorbis_get_samples_short_interleaved(
                vorbis, spec.channels, oggPcmBuffer.data(),
                static_cast<int>(oggPcmBuffer.size()));
            if (frames <= 0) {
                return 0;
            }
            currentFrame += static_cast<uint64_t>(frames);
            const int bytes = frames * spec.channels * static_cast<int>(sizeof(int16_t));
            SDL_PutAudioStreamData(sdlStream, oggPcmBuffer.data(), bytes);
            return bytes;
        }

        if (kind == Kind::Wav && wavStream) {
            if (currentFrame >= totalFrames) return 0;
            const uint64_t framesLeft = totalFrames - currentFrame;
            const uint64_t maxBytes = std::min<uint64_t>(
                wavByteBuffer.size(), framesLeft * wavBlockAlign);
            const std::size_t got = wavStream->read(
                wavByteBuffer.data(), static_cast<std::size_t>(maxBytes));
            const std::size_t alignedBytes = (got / wavBlockAlign) * wavBlockAlign;
            if (alignedBytes == 0) return 0;
            const std::size_t framesRead = alignedBytes / wavBlockAlign;
            currentFrame += framesRead;

            if (wavIs24BitPcm) {
                const std::size_t sampleCount =
                    framesRead * static_cast<std::size_t>(spec.channels);
                for (std::size_t i = 0; i < sampleCount; ++i) {
                    const uint32_t b0 = wavByteBuffer[i * 3 + 0];
                    const uint32_t b1 = wavByteBuffer[i * 3 + 1];
                    const uint32_t b2 = wavByteBuffer[i * 3 + 2];
                    wavS32Buffer[i] = static_cast<int32_t>(
                        (b0 << 8u) | (b1 << 16u) | (b2 << 24u));
                }
                const int outBytes =
                    static_cast<int>(sampleCount * sizeof(int32_t));
                SDL_PutAudioStreamData(sdlStream, wavS32Buffer.data(), outBytes);
                return outBytes;
            }

            SDL_PutAudioStreamData(sdlStream, wavByteBuffer.data(),
                                   static_cast<int>(alignedBytes));
            return static_cast<int>(alignedBytes);
        }

        return 0;
    }
};

} // namespace

struct AudioSystem::Impl {
    SDL_AudioDeviceID deviceId = 0;
    SDL_AudioSpec deviceSpec{};

    std::shared_ptr<Sound> currentMusic;
    StreamingMusicDecoder musicDecoder;
    SDL_AudioStream* musicStream = nullptr;
    bool loopMusic = false;
    float musicVolume = 1.0f;

    struct ActiveSfx {
        SDL_AudioStream* stream = nullptr;
        float baseVolume = 1.0f;
    };
    std::vector<ActiveSfx> activeSfx;
    float sfxVolume = 1.0f;
    float timeDilation = 1.0f;
    float lowPassCutoff = 22000.0f;
    float lpfState[2] = {0.0f, 0.0f};
    float timeAccumulator = 0.0f;

    void applyFrequencyRatio() {
        const float pitch = std::lerp(0.6f, 1.0f, timeDilation);
        if (musicStream) {
            SDL_SetAudioStreamFrequencyRatio(musicStream, pitch);
        }
        for (auto &sfx : activeSfx) {
            if (sfx.stream) {
                SDL_SetAudioStreamFrequencyRatio(sfx.stream, pitch);
            }
        }
    }

    static void SDLCALL postmixCallback(void *userdata, const SDL_AudioSpec *spec, float *buffer, int buflen) {
        auto *impl = static_cast<AudioSystem::Impl *>(userdata);
        if (!impl || impl->lowPassCutoff >= 18000.0f || !buffer) {
            return;
        }
        const int sampleCount = buflen / static_cast<int>(sizeof(float));
        const int channels = (spec && spec->channels > 0) ? spec->channels : 2;
        const float sampleRate = (spec && spec->freq > 0) ? static_cast<float>(spec->freq) : 48000.0f;
        const float dt = 1.0f / sampleRate;
        constexpr float kTwoPi = 6.2831853f;
        const float rc = 1.0f / (kTwoPi * std::max(20.0f, impl->lowPassCutoff));
        const float alpha = std::clamp(dt / (rc + dt), 0.001f, 1.0f);

        for (int i = 0; i < sampleCount; ++i) {
            int ch = (channels > 1) ? (i % channels) : 0;
            if (ch >= 2) ch = 1;
            impl->lpfState[ch] += alpha * (buffer[i] - impl->lpfState[ch]);
            buffer[i] = impl->lpfState[ch];
        }
    }
};

AudioSystem::AudioSystem() : m_impl(std::make_unique<Impl>()) {
    SDL_zero(m_impl->deviceSpec);
}

AudioSystem::~AudioSystem() {
    shutdown();
}

bool AudioSystem::initialize() {
    // Ignore SDL's internal duplicate-audio-device assert popup (dual audio init).
    SDL_SetAssertionHandler(
        [](const SDL_AssertData *data, void *userdata) -> SDL_AssertState {
            if (data && data->function &&
                std::string_view(data->function) == "SDL_AddAudioDevice") {
                return SDL_ASSERTION_IGNORE;
            }
            return SDL_GetDefaultAssertionHandler()(data, userdata);
        },
        nullptr);

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        LOG_ERROR() << "Failed to initialize SDL Audio subsystem: " << SDL_GetError();
        return false;
    }

    // Set sample frames hint to 2048 to prevent underruns
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "2048", SDL_HINT_OVERRIDE);

    m_impl->deviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (m_impl->deviceId == 0) {
        LOG_ERROR() << "Failed to open default playback audio device: " << SDL_GetError();
        return false;
    }

    int sampleFrames = 0;
    if (!SDL_GetAudioDeviceFormat(m_impl->deviceId, &m_impl->deviceSpec, &sampleFrames)) {
        LOG_ERROR() << "Failed to query audio device format: " << SDL_GetError();
        SDL_CloseAudioDevice(m_impl->deviceId);
        m_impl->deviceId = 0;
        return false;
    }

    // Set postmix low-pass filter callback
    SDL_SetAudioPostmixCallback(m_impl->deviceId, Impl::postmixCallback, m_impl.get());

    // Resume the physical device playback thread
    SDL_ResumeAudioDevice(m_impl->deviceId);

    // Pre-create and pre-bind a pool of 16 SFX streams to prevent main-thread block
    const int poolSize = 16;
    m_impl->activeSfx.resize(poolSize);
    for (int i = 0; i < poolSize; ++i) {
        m_impl->activeSfx[i].stream = SDL_CreateAudioStream(&m_impl->deviceSpec, &m_impl->deviceSpec);
        if (m_impl->activeSfx[i].stream) {
            SDL_BindAudioStream(m_impl->deviceId, m_impl->activeSfx[i].stream);
            SDL_ResumeAudioStreamDevice(m_impl->activeSfx[i].stream);
        }
        m_impl->activeSfx[i].baseVolume = 1.0f;
    }

    LOG_INFO() << "AudioSystem initialized successfully. Device Spec: format="
               << m_impl->deviceSpec.format << ", channels=" << (int)m_impl->deviceSpec.channels
               << ", freq=" << m_impl->deviceSpec.freq << ", buffer=" << sampleFrames << " frames.";
    return true;
}

void AudioSystem::shutdown() {
    if (!m_impl) {
        return;
    }

    stopMusic();

    for (auto& sfx : m_impl->activeSfx) {
        if (sfx.stream) {
            SDL_UnbindAudioStream(sfx.stream);
            SDL_DestroyAudioStream(sfx.stream);
            sfx.stream = nullptr;
        }
    }
    m_impl->activeSfx.clear();

    if (m_impl->deviceId != 0) {
        SDL_SetAudioPostmixCallback(m_impl->deviceId, nullptr, nullptr);
        SDL_CloseAudioDevice(m_impl->deviceId);
        m_impl->deviceId = 0;
    }
}

void AudioSystem::update(float deltaTime) {
    m_impl->timeAccumulator += deltaTime;

    const float TIME_STEP = 1.0f / 60.0f;
    if (m_impl->timeAccumulator < TIME_STEP) {
        return;
    }

    while (m_impl->timeAccumulator >= TIME_STEP) {
        m_impl->timeAccumulator -= TIME_STEP;
    }

    // SFX streams are pre-allocated and bound in a pool, no per-frame pruning needed.

    // Monitor music stream for refilling (streaming or buffered)
    if (m_impl->musicStream && m_impl->musicDecoder.kind != StreamingMusicDecoder::Kind::None) {
        if (m_impl->deviceId != 0 && SDL_GetAudioStreamDevice(m_impl->musicStream) == 0) {
            SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream);
            SDL_ResumeAudioStreamDevice(m_impl->musicStream);
        }
        const int targetBytes = m_impl->deviceSpec.freq * m_impl->deviceSpec.channels * 2; // ~1s
        int avail = SDL_GetAudioStreamAvailable(m_impl->musicStream);
        bool hitEof = false;
        while (avail < targetBytes) {
            const int pushed = m_impl->musicDecoder.decodeAndQueueChunk(m_impl->musicStream);
            if (pushed <= 0) {
                if (m_impl->loopMusic && m_impl->musicDecoder.seekFrame(0)) {
                    const int retry = m_impl->musicDecoder.decodeAndQueueChunk(m_impl->musicStream);
                    if (retry <= 0) {
                        hitEof = true;
                        break;
                    }
                } else {
                    hitEof = true;
                    break;
                }
            }
            avail = SDL_GetAudioStreamAvailable(m_impl->musicStream);
        }
        if (hitEof && !m_impl->loopMusic && SDL_GetAudioStreamAvailable(m_impl->musicStream) <= 0) {
            stopMusic();
        }
    } else if (m_impl->musicStream && m_impl->currentMusic && m_impl->currentMusic->m_impl) {
        if (m_impl->deviceId != 0 && SDL_GetAudioStreamDevice(m_impl->musicStream) == 0) {
            SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream);
            SDL_ResumeAudioStreamDevice(m_impl->musicStream);
        }
        int avail = SDL_GetAudioStreamAvailable(m_impl->musicStream);

        int specBytesPerSec = m_impl->deviceSpec.freq * m_impl->deviceSpec.channels * 2;
        int threshold = specBytesPerSec;
        threshold = std::min(threshold, static_cast<int>(m_impl->currentMusic->m_impl->buffer.size() / 2));

        if (avail < threshold) {
            if (m_impl->loopMusic) {
                SDL_PutAudioStreamData(
                    m_impl->musicStream,
                    m_impl->currentMusic->m_impl->buffer.data(),
                    static_cast<int>(m_impl->currentMusic->m_impl->buffer.size()));
            } else if (avail <= 0) {
                stopMusic();
            }
        }
    }
}

void AudioSystem::playSound(std::shared_ptr<Sound> sound, float volume) {
    if (m_impl->deviceId == 0 || !sound || !sound->m_impl) {
        return;
    }

    Impl::ActiveSfx* targetChannel = nullptr;
    int minAvail = -1;

    for (auto& sfx : m_impl->activeSfx) {
        if (sfx.stream) {
            int avail = SDL_GetAudioStreamAvailable(sfx.stream);
            if (avail <= 0) {
                targetChannel = &sfx;
                break;
            }
            if (minAvail == -1 || avail < minAvail) {
                minAvail = avail;
                targetChannel = &sfx;
            }
        }
    }

    if (!targetChannel || !targetChannel->stream) {
        return;
    }

    SDL_ClearAudioStream(targetChannel->stream);
    SDL_SetAudioStreamFormat(targetChannel->stream, &sound->m_impl->spec, nullptr);

    targetChannel->baseVolume = volume;
    SDL_SetAudioStreamGain(targetChannel->stream, volume * m_impl->sfxVolume);
    SDL_SetAudioStreamFrequencyRatio(targetChannel->stream,
                                     std::lerp(0.6f, 1.0f, m_impl->timeDilation));

    SDL_PutAudioStreamData(
        targetChannel->stream,
        sound->m_impl->buffer.data(),
        static_cast<int>(sound->m_impl->buffer.size()));
    SDL_ResumeAudioStreamDevice(targetChannel->stream);
}

void AudioSystem::playMusic(std::shared_ptr<Sound> music, bool loop, float volume) {
    if (m_impl->deviceId == 0 || !music || !music->m_impl) {
        return;
    }

    stopMusic();

    m_impl->currentMusic = music;
    m_impl->loopMusic = loop;
    m_impl->musicVolume = volume;

    m_impl->musicStream = SDL_CreateAudioStream(&music->m_impl->spec, &m_impl->deviceSpec);
    if (!m_impl->musicStream) {
        LOG_ERROR() << "Failed to create audio stream for BGM: " << SDL_GetError();
        m_impl->currentMusic.reset();
        return;
    }

    if (!SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream)) {
        LOG_ERROR() << "Failed to bind BGM stream to device: " << SDL_GetError();
        SDL_DestroyAudioStream(m_impl->musicStream);
        m_impl->musicStream = nullptr;
        m_impl->currentMusic.reset();
        return;
    }

    SDL_SetAudioStreamGain(m_impl->musicStream, m_impl->musicVolume);
    SDL_SetAudioStreamFrequencyRatio(m_impl->musicStream,
                                     std::lerp(0.6f, 1.0f, m_impl->timeDilation));
    SDL_PutAudioStreamData(
        m_impl->musicStream,
        music->m_impl->buffer.data(),
        static_cast<int>(music->m_impl->buffer.size()));
    SDL_ResumeAudioStreamDevice(m_impl->musicStream);

    LOG_INFO() << "Started playing background music.";
}

bool AudioSystem::playMusicStream(const std::string& path, bool loop, float volume) {
    if (m_impl->deviceId == 0) {
        LOG_ERROR() << "AudioSystem: cannot stream music before initialize()";
        return false;
    }

    stopMusic();

    if (!m_impl->musicDecoder.open(path)) {
        return false;
    }

    m_impl->loopMusic = loop;
    m_impl->musicVolume = volume;

    m_impl->musicStream = SDL_CreateAudioStream(&m_impl->musicDecoder.spec, &m_impl->deviceSpec);
    if (!m_impl->musicStream) {
        LOG_ERROR() << "Failed to create audio stream for streaming BGM: " << SDL_GetError();
        m_impl->musicDecoder.close();
        return false;
    }

    if (!SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream)) {
        LOG_ERROR() << "Failed to bind streaming BGM to device: " << SDL_GetError();
        SDL_DestroyAudioStream(m_impl->musicStream);
        m_impl->musicStream = nullptr;
        m_impl->musicDecoder.close();
        return false;
    }

    SDL_SetAudioStreamGain(m_impl->musicStream, m_impl->musicVolume);
    SDL_SetAudioStreamFrequencyRatio(m_impl->musicStream,
                                     std::lerp(0.6f, 1.0f, m_impl->timeDilation));

    // Pre-fill initial chunks (~0.5s).
    const int prefillBytes = (m_impl->deviceSpec.freq * m_impl->deviceSpec.channels * 2) / 2;
    while (SDL_GetAudioStreamAvailable(m_impl->musicStream) < prefillBytes) {
        if (m_impl->musicDecoder.decodeAndQueueChunk(m_impl->musicStream) <= 0) {
            break;
        }
    }
    SDL_ResumeAudioStreamDevice(m_impl->musicStream);

    LOG_INFO() << "Started streaming music: " << path;
    return true;
}

bool AudioSystem::seekMusic(double seconds) {
    if (!m_impl->musicStream ||
        m_impl->musicDecoder.kind == StreamingMusicDecoder::Kind::None ||
        m_impl->musicDecoder.spec.freq <= 0) {
        return false;
    }
    const double clampedSec = std::max(0.0, seconds);
    const uint64_t targetFrame =
        static_cast<uint64_t>(clampedSec * static_cast<double>(m_impl->musicDecoder.spec.freq));
    if (!m_impl->musicDecoder.seekFrame(targetFrame)) {
        return false;
    }
    SDL_ClearAudioStream(m_impl->musicStream);
    m_impl->musicDecoder.decodeAndQueueChunk(m_impl->musicStream);
    return true;
}

double AudioSystem::getMusicPositionSeconds() const {
    if (m_impl->musicDecoder.kind == StreamingMusicDecoder::Kind::None ||
        m_impl->musicDecoder.spec.freq <= 0) {
        return 0.0;
    }
    return static_cast<double>(m_impl->musicDecoder.currentFrame) /
           static_cast<double>(m_impl->musicDecoder.spec.freq);
}

double AudioSystem::getMusicDurationSeconds() const {
    if (m_impl->musicDecoder.kind == StreamingMusicDecoder::Kind::None ||
        m_impl->musicDecoder.spec.freq <= 0) {
        return 0.0;
    }
    return static_cast<double>(m_impl->musicDecoder.totalFrames) /
           static_cast<double>(m_impl->musicDecoder.spec.freq);
}

bool AudioSystem::isMusicStreaming() const noexcept {
    return m_impl && m_impl->musicStream != nullptr &&
           m_impl->musicDecoder.kind != StreamingMusicDecoder::Kind::None;
}

void AudioSystem::stopMusic() {
    if (m_impl->musicStream) {
        SDL_UnbindAudioStream(m_impl->musicStream);
        SDL_DestroyAudioStream(m_impl->musicStream);
        m_impl->musicStream = nullptr;
    }
    m_impl->musicDecoder.close();
    m_impl->currentMusic.reset();
    m_impl->loopMusic = false;
}

bool AudioSystem::isMusicPlaying() const {
    return m_impl->musicStream != nullptr &&
           (m_impl->currentMusic != nullptr ||
            m_impl->musicDecoder.kind != StreamingMusicDecoder::Kind::None);
}

void AudioSystem::setMusicVolume(float volume) {
    m_impl->musicVolume = volume;
    if (m_impl->musicStream) {
        SDL_SetAudioStreamGain(m_impl->musicStream, m_impl->musicVolume);
    }
}

float AudioSystem::getMusicVolume() const {
    return m_impl->musicVolume;
}

void AudioSystem::setSfxVolume(float volume) {
    m_impl->sfxVolume = volume;
    for (auto& sfx : m_impl->activeSfx) {
        if (sfx.stream) {
            SDL_SetAudioStreamGain(sfx.stream, sfx.baseVolume * m_impl->sfxVolume);
        }
    }
}

float AudioSystem::getSfxVolume() const {
    return m_impl->sfxVolume;
}

void AudioSystem::setTimeDilation(float dilation) {
    if (!m_impl) {
        return;
    }
    m_impl->timeDilation = std::clamp(dilation, 0.25f, 1.0f);
    m_impl->applyFrequencyRatio();
    const float norm =
        std::clamp((m_impl->timeDilation - 0.25f) / 0.75f, 0.0f, 1.0f);
    m_impl->lowPassCutoff = std::lerp(450.0f, 22000.0f, norm * norm);
}

float AudioSystem::getTimeDilation() const {
    return m_impl ? m_impl->timeDilation : 1.0f;
}

} // namespace thengine
