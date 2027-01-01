#pragma once

#include "Project.h"

#include <atomic>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace minidaw {

enum class AudioFormat { Wav, Ogg, Mp3 };

struct AudioFormatInfo {
    AudioFormat format;
    const char* label;
    const char* extension; ///< With the dot.
};
[[nodiscard]] std::span<const AudioFormatInfo> audioFormats();
/// Sample rates in Hz that every format supports, highest first.
[[nodiscard]] std::span<const int> exportSampleRates();

/// Shared between the exporting thread and the one that waits for it.
struct ExportProgress {
    std::atomic<float> done{0}; ///< 0 to 1.
    std::atomic<bool> cancel{false};
};
/// Thrown when `cancel` was set.
struct ExportCancelled {};

/** The arrangement from beat zero to its end as it plays, with mute, solo and master
 * volume, as 48 kHz frames. Note releases and effect tails ring out after the
 * end, within the engine's limit of five minutes. The whole song is turned
 * down when it would clip. Throws std::invalid_argument for invalid projects.
 */
std::vector<thengine::audio::synth::StereoFrame> renderSong(const Json& project, ExportProgress& progress);

/// Convert 48 kHz frames with a band-limited filter.
std::vector<thengine::audio::synth::StereoFrame>
resample(std::span<const thengine::audio::synth::StereoFrame> input, int sampleRate, ExportProgress& progress);

/** Render and encode the song. Replaces `destination` only after the whole file is
 * written. Run it outside the UI thread. Throws std::exception types for errors.
 */
void exportSong(const Json& project, const std::filesystem::path& destination, AudioFormat format,
                int sampleRate, ExportProgress& progress);

/// Folder, name and the format's extension. An extension already typed is not repeated.
/// Throws std::invalid_argument for a name that is not a valid file name.
std::filesystem::path exportPath(const std::filesystem::path& folder, const std::string& name, AudioFormat format);

} // namespace minidaw
