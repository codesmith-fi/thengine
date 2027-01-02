#include "Export.h"

#include <lame.h>
#include <vorbis/vorbisenc.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <memory>
#include <numbers>
#include <numeric>
#include <stdexcept>
#include <string_view>

namespace minidaw {
namespace {

using namespace thengine::audio;
using synth::StereoFrame;

constexpr std::array kFormats{AudioFormatInfo{AudioFormat::Wav, "WAV", ".wav"},
                              AudioFormatInfo{AudioFormat::Ogg, "OGG", ".ogg"},
                              AudioFormatInfo{AudioFormat::Mp3, "MP3", ".mp3"}};
constexpr std::array kSampleRates{48000, 44100, 32000, 22050, 16000, 11025};

constexpr double kMaxSeconds = 300; // The synthesizer's limit for one score.
constexpr double kMaxTail = 30;
constexpr float kSilence = 1e-4f; // -80 dB
constexpr std::size_t kBlock = 4096;
// Shares of the progress bar.
constexpr float kRendered = .6f;
constexpr float kResampled = .8f;

void advance(ExportProgress& progress, float from, float to, std::size_t done, std::size_t total) {
    if (progress.cancel) throw ExportCancelled{};
    progress.done = from + (to - from) * static_cast<float>(done) / static_cast<float>(std::max<std::size_t>(total, 1));
}

void write(std::ostream& out, const void* data, std::size_t size) {
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    if (!out) throw std::runtime_error("Could not write the audio file. Check the free disk space.");
}

void writeWav(std::ostream& out, std::span<const StereoFrame> song, int rate, ExportProgress& progress) {
    std::vector<unsigned char> bytes;
    const auto number = [&](std::uint32_t value, int size) {
        for (int i = 0; i < size; ++i) bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
    };
    const auto tag = [&](std::string_view text) { bytes.insert(bytes.end(), text.begin(), text.end()); };
    const auto dataSize = static_cast<std::uint32_t>(song.size() * 4);
    tag("RIFF"); number(36 + dataSize, 4); tag("WAVE");
    tag("fmt "); number(16, 4); number(1, 2); number(2, 2);
    number(static_cast<std::uint32_t>(rate), 4); number(static_cast<std::uint32_t>(rate) * 4, 4);
    number(4, 2); number(16, 2);
    tag("data"); number(dataSize, 4);
    for (std::size_t start = 0; start < song.size(); start += kBlock) {
        for (const auto& frame : song.subspan(start, std::min(kBlock, song.size() - start)))
            for (const float sample : {frame.left, frame.right})
                number(static_cast<std::uint16_t>(synth::floatToS16(sample)), 2);
        write(out, bytes.data(), bytes.size());
        bytes.clear();
        advance(progress, kResampled, 1, start, song.size());
    }
}

void writeOgg(std::ostream& out, std::span<const StereoFrame> song, int rate, ExportProgress& progress) {
    struct Encoder {
        vorbis_info info{};
        vorbis_comment comment{};
        vorbis_dsp_state dsp{};
        vorbis_block block{};
        ogg_stream_state stream{};
        Encoder() { vorbis_info_init(&info); vorbis_comment_init(&comment); }
        ~Encoder() {
            ogg_stream_clear(&stream);
            vorbis_block_clear(&block);
            vorbis_dsp_clear(&dsp);
            vorbis_comment_clear(&comment);
            vorbis_info_clear(&info);
        }
    } encoder;
    // Quality 0.6 is about 192 kbit/s at 44.1 kHz.
    if (vorbis_encode_init_vbr(&encoder.info, 2, rate, .6f) != 0 ||
        vorbis_analysis_init(&encoder.dsp, &encoder.info) != 0 ||
        vorbis_block_init(&encoder.dsp, &encoder.block) != 0 || ogg_stream_init(&encoder.stream, 1) != 0)
        throw std::runtime_error("The OGG encoder does not support these settings.");
    ogg_page page;
    const auto writePage = [&] {
        write(out, page.header, static_cast<std::size_t>(page.header_len));
        write(out, page.body, static_cast<std::size_t>(page.body_len));
    };
    std::array<ogg_packet, 3> headers{};
    vorbis_analysis_headerout(&encoder.dsp, &encoder.comment, &headers[0], &headers[1], &headers[2]);
    for (auto& header : headers) ogg_stream_packetin(&encoder.stream, &header);
    while (ogg_stream_flush(&encoder.stream, &page)) writePage();

    const auto drain = [&] {
        ogg_packet packet;
        while (vorbis_analysis_blockout(&encoder.dsp, &encoder.block) == 1) {
            vorbis_analysis(&encoder.block, nullptr);
            vorbis_bitrate_addblock(&encoder.block);
            while (vorbis_bitrate_flushpacket(&encoder.dsp, &packet)) {
                ogg_stream_packetin(&encoder.stream, &packet);
                while (ogg_stream_pageout(&encoder.stream, &page)) writePage();
            }
        }
    };
    for (std::size_t start = 0; start < song.size(); start += kBlock) {
        const auto block = song.subspan(start, std::min(kBlock, song.size() - start));
        float** channels = vorbis_analysis_buffer(&encoder.dsp, static_cast<int>(block.size()));
        for (std::size_t i = 0; i < block.size(); ++i) {
            channels[0][i] = block[i].left;
            channels[1][i] = block[i].right;
        }
        vorbis_analysis_wrote(&encoder.dsp, static_cast<int>(block.size()));
        drain();
        advance(progress, kResampled, 1, start, song.size());
    }
    vorbis_analysis_wrote(&encoder.dsp, 0);
    drain();
    while (ogg_stream_flush(&encoder.stream, &page)) writePage();
}

void writeMp3(std::ostream& out, std::span<const StereoFrame> song, int rate, ExportProgress& progress) {
    const std::unique_ptr<lame_global_flags, decltype(&lame_close)> encoder(lame_init(), lame_close);
    if (!encoder) throw std::runtime_error("Could not start the MP3 encoder.");
    auto* lame = encoder.get();
    lame_set_num_channels(lame, 2);
    lame_set_in_samplerate(lame, rate);
    lame_set_out_samplerate(lame, rate);
    lame_set_num_samples(lame, static_cast<unsigned long>(song.size()));
    // Variable rate, about 190 kbit/s at 44.1 kHz.
    lame_set_VBR(lame, vbr_default);
    lame_set_VBR_quality(lame, 2);
    if (lame_init_params(lame) < 0) throw std::runtime_error("The MP3 encoder does not support these settings.");
    std::vector<unsigned char> buffer(kBlock * 5 / 4 + 7200);
    const auto flush = [&](int size) {
        if (size < 0) throw std::runtime_error("MP3 encoding failed.");
        write(out, buffer.data(), static_cast<std::size_t>(size));
    };
    static_assert(sizeof(StereoFrame) == 2 * sizeof(float));
    for (std::size_t start = 0; start < song.size(); start += kBlock) {
        const auto count = std::min(kBlock, song.size() - start);
        flush(lame_encode_buffer_interleaved_ieee_float(lame, &song[start].left, static_cast<int>(count),
                                                        buffer.data(), static_cast<int>(buffer.size())));
        advance(progress, kResampled, 1, start, song.size());
    }
    flush(lame_encode_flush(lame, buffer.data(), static_cast<int>(buffer.size())));
    // The first frame was reserved for the seek table and the exact length.
    const auto size = lame_get_lametag_frame(lame, buffer.data(), buffer.size());
    if (size > buffer.size()) throw std::runtime_error("MP3 encoding failed.");
    out.seekp(0);
    write(out, buffer.data(), size);
}

} // namespace

std::span<const AudioFormatInfo> audioFormats() { return kFormats; }
std::span<const int> exportSampleRates() { return kSampleRates; }

std::vector<StereoFrame> renderSong(const Json& project, ExportProgress& progress) {
    auto score = compileScore(project, true);
    auto& song = score.sequence;
    if (std::ranges::all_of(song.tracks, [](const auto& track) { return track.notes.empty(); }))
        throw std::invalid_argument("Add notes before exporting the song.");
    const double secondsPerBeat = 60 / song.bpm;
    const double beats = musicLoopBeats(song);
    const double length = beats * secondsPerBeat;
    // Lengthen the score so that the last notes and echoes ring out after the end.
    double end = beats;
    for (const auto& track : song.tracks)
        for (const auto& note : track.notes) end = std::max(end, note.beat + note.duration);
    song.loopBars = 0;
    song.loopStartBeat = 0; // The export plays the intro and the loop once.
    song.loopBeats = std::max(beats, std::min(end * secondsPerBeat + kMaxTail, kMaxSeconds) / secondsPerBeat);

    std::vector<StereoFrame> result(
        static_cast<std::size_t>(std::llround(song.loopBeats * secondsPerBeat * synth::kSampleRate)));
    RealtimeMusicOptions options;
    options.loop = false;
    options.trackCapacity = 32;
    options.instrumentCapacity = 32;
    options.voiceLimit = 64;
    options.oscillatorLimit = 128;
    options.deriveNoiseSeed = score.effects.noiseSeed.has_value();
    options.seed = score.effects.noiseSeed.value_or(0);
    options.reverb = score.effects.reverb;
    options.delays = score.effects.delays;
    options.automation = score.effects.automation;
    options.delayBeats = score.effects.delayBeats;
    options.ducking = score.effects.ducking;
    std::unique_ptr<RealtimeMusic> music;
    try {
        music = std::make_unique<RealtimeMusic>(song, std::move(options));
    } catch (const std::invalid_argument&) {
        // Too dense for live synthesis. The offline renderer below reports other errors.
    }
    for (std::size_t start = 0; music && start < result.size(); start += kBlock) {
        music->render(std::span(result).subspan(start, std::min(kBlock, result.size() - start)));
        advance(progress, 0, kRendered, start, result.size());
    }
    // The offline renderer has no voice limit.
    if (!music || music->stats().stolenVoices) {
        const auto pcm = renderMusicLoop(song, score.effects);
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = {static_cast<float>(pcm[2 * i]) / 32767.0f, static_cast<float>(pcm[2 * i + 1]) / 32767.0f};
        advance(progress, 0, kRendered, 1, 1);
    }

    const float volume = project.at("volume").get<float>() / 100;
    float peak = 0;
    for (auto& frame : result) {
        frame.left *= volume;
        frame.right *= volume;
        peak = std::max({peak, std::abs(frame.left), std::abs(frame.right)});
    }
    auto used = result.size();
    const auto minimum = std::min(used, static_cast<std::size_t>(std::llround(length * synth::kSampleRate)));
    while (used > minimum && std::abs(result[used - 1].left) < kSilence && std::abs(result[used - 1].right) < kSilence)
        --used;
    // A tail that is still sounding at the limit must not end in a click.
    if (used == result.size()) {
        constexpr std::size_t fade = 480;
        for (std::size_t i = 0; i < std::min(fade, used); ++i) {
            const float gain = static_cast<float>(i) / fade;
            result[used - 1 - i].left *= gain;
            result[used - 1 - i].right *= gain;
        }
    }
    result.resize(used);
    if (peak > 1)
        for (auto& frame : result) { frame.left /= peak; frame.right /= peak; }
    return result;
}

std::vector<StereoFrame> resample(std::span<const StereoFrame> input, int sampleRate, ExportProgress& progress) {
    if (sampleRate == synth::kSampleRate) return {input.begin(), input.end()};
    if (sampleRate < 8000 || sampleRate > synth::kSampleRate) throw std::invalid_argument("Unsupported sample rate.");
    const auto common = std::gcd(sampleRate, static_cast<int>(synth::kSampleRate));
    const auto phases = static_cast<std::size_t>(sampleRate / common);
    const auto step = static_cast<std::size_t>(synth::kSampleRate / common);
    // A Blackman-windowed sinc for every position between two input samples. The
    // transition band ends at the new Nyquist frequency, so nothing folds back.
    constexpr double kZeros = 48;
    const double ratio = static_cast<double>(sampleRate) / synth::kSampleRate;
    const double cutoff = ratio * (1 - 3 / kZeros);
    const auto half = static_cast<std::ptrdiff_t>(std::ceil(kZeros / ratio));
    const auto taps = static_cast<std::size_t>(2 * half);
    std::vector<float> filter(phases * taps);
    for (std::size_t phase = 0; phase < phases; ++phase) {
        const auto row = std::span(filter).subspan(phase * taps, taps);
        double sum = 0;
        std::vector<double> weights(taps);
        for (std::size_t i = 0; i < taps; ++i) {
            const double x = static_cast<double>(static_cast<std::ptrdiff_t>(i) - half + 1) -
                             static_cast<double>(phase) / static_cast<double>(phases);
            const double angle = std::numbers::pi * x / static_cast<double>(half);
            const double sinc = x == 0 ? 1 : std::sin(std::numbers::pi * cutoff * x) / (std::numbers::pi * cutoff * x);
            weights[i] = sinc * (.42 + .5 * std::cos(angle) + .08 * std::cos(2 * angle));
            sum += weights[i];
        }
        for (std::size_t i = 0; i < taps; ++i) row[i] = static_cast<float>(weights[i] / sum);
    }
    std::vector<StereoFrame> output((input.size() * phases + step - 1) / step);
    const auto size = static_cast<std::ptrdiff_t>(input.size());
    for (std::size_t i = 0; i < output.size(); ++i) {
        if (i % kBlock == 0) advance(progress, kRendered, kResampled, i, output.size());
        const auto first = static_cast<std::ptrdiff_t>(i * step / phases) - half + 1;
        const float* row = &filter[i * step % phases * taps];
        const auto from = std::max<std::ptrdiff_t>(0, -first);
        const auto to = std::min(static_cast<std::ptrdiff_t>(taps), size - first);
        for (auto k = from; k < to; ++k) {
            const auto& frame = input[static_cast<std::size_t>(first + k)];
            output[i].left += row[k] * frame.left;
            output[i].right += row[k] * frame.right;
        }
    }
    // Filtering can overshoot a peak that was at full scale.
    float peak = 1;
    for (const auto& frame : output) peak = std::max({peak, std::abs(frame.left), std::abs(frame.right)});
    if (peak > 1)
        for (auto& frame : output) { frame.left /= peak; frame.right /= peak; }
    return output;
}

void exportSong(const Json& project, const std::filesystem::path& destination, AudioFormat format,
                int sampleRate, ExportProgress& progress) {
    const auto song = resample(renderSong(project, progress), sampleRate, progress);
    auto temporary = destination;
    temporary += ".tmp";
    try {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write to this folder.");
        switch (format) {
        case AudioFormat::Wav: writeWav(out, song, sampleRate, progress); break;
        case AudioFormat::Ogg: writeOgg(out, song, sampleRate, progress); break;
        case AudioFormat::Mp3: writeMp3(out, song, sampleRate, progress); break;
        }
        out.close();
        if (!out) throw std::runtime_error("Could not finish writing the audio file.");
        std::filesystem::rename(temporary, destination);
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw;
    }
    progress.done = 1;
}

std::filesystem::path exportPath(const std::filesystem::path& folder, const std::string& name, AudioFormat format) {
    const auto& info = *std::ranges::find(kFormats, format, &AudioFormatInfo::format);
    auto stem = name;
    const auto first = stem.find_first_not_of(' ');
    stem = first == std::string::npos ? "" : stem.substr(first, stem.find_last_not_of(' ') - first + 1);
    const std::string_view extension = info.extension;
    if (stem.size() >= extension.size() &&
        std::equal(extension.begin(), extension.end(), stem.end() - static_cast<std::ptrdiff_t>(extension.size()),
                   [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b + 32 : b); }))
        stem.resize(stem.size() - extension.size());
    if (stem.empty()) throw std::invalid_argument("Enter a name for the file.");
    if (stem == "." || stem == ".." || std::ranges::any_of(stem, [](unsigned char c) {
            return c < 32 || std::string_view("/\\:*?\"<>|").find(static_cast<char>(c)) != std::string_view::npos;
        })) throw std::invalid_argument("The name cannot contain / \\ : * ? \" < > |");
    stem += extension;
    return folder / std::filesystem::path(std::u8string(stem.begin(), stem.end()));
}

} // namespace minidaw
