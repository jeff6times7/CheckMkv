#include "measurements.h"
#include <matroskaattachedfile.h>
#include <matroskachapter.h>
#include <matroskachapteredition.h>
#include <matroskaattachments.h>
#include <matroskachapters.h>
#include <matroskafile.h>
#include <matroskaproperties.h>
#include <matroskatag.h>
#include <tdebuglistener.h>
#include <tfilestream.h>
#include <tpropertymap.h>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <utility>

namespace fs = std::filesystem;

static void printMeasurements(const CheckMkv::Measurements &m, bool fast = false) {
    const auto peak = [](const char *label, CheckMkv::Peak sample, const char *limit,
                         bool width = false) {
        std::cout << "    " << label << ": ";
        if (sample.value < 0) std::cout << "n/a";
        else if (width && sample.value == 9) std::cout << ">=9";
        else std::cout << sample.value;
        std::cout << " (limit " << limit << ")\n";
    };

    std::cout << (fast ? "  Fast scan measurements:\n" : "  Parser measurements:\n");
    if (m.elementLimit >= 0)
        peak("Peak elements across sections", m.elements, std::to_string(m.elementLimit).c_str());
    else
        peak("Peak elements per recursive read", m.elements, "50,000");
    const auto &section = m.overLimit;
    if (section.name) {
        std::cout << "    Section exceeding element limit: " << section.name << '\n';
        if (section.complete) {
            std::cout << "    Total elements in " << section.name << ": " << section.elements
                      << (m.elementLimit >= 0 ? "\n" : " (limit 50,000)\n");
            if (section.cuePoints) std::cout << "    Cue points: " << section.cuePoints << '\n';
        } else {
            std::cout << "    Total elements unavailable (incomplete section scan)\n";
        }
    }
    peak("Peak children per parent", m.children, "50,000");
    peak("Maximum nesting depth", m.depth, "64");
    peak("Longest element ID in bytes", m.idBytes, "4", true);
    peak("Longest size VINT in bytes", m.sizeBytes, "8", true);
    peak("Chained SeekHead requests", m.seekHeads, "8 followed");
    std::cout << "    Float sizes in bytes: ";
    if (m.floatSizes.empty()) std::cout << "n/a";
    for (auto size : m.floatSizes) {
        if (size != *m.floatSizes.begin()) std::cout << ", ";
        std::cout << size;
    }
    std::cout << " (allowed 0, 4, 8)\n";
    peak("Segment scan window in bytes", m.scanWindow,
         fast ? "524,288" : "full segment, 524,288 only in fast mode");
}

class Diagnostics : public TagLib::DebugListener {
public:
    void printMessage(const TagLib::String &message) override {
        // Bound the output even if a malformed file triggers repeated errors.
        if (count++ >= 20) {
            if (count == 21) messages += "  Further TagLib messages omitted.\n";
            return;
        }
        messages += "  " + message.to8Bit(true);
    }

    std::string messages;
    unsigned count = 0;
};

static void printDetails(const TagLib::Matroska::File &mkv) {
    if (const auto *p = mkv.audioProperties()) {
        std::cout << "  Document type: " << p->docType() << " (version " << p->docTypeVersion() << ")\n"
                  << "  Segment title: " << p->title() << '\n'
                  << "  Duration: " << p->lengthInMilliseconds() << " ms\n"
                  << "  Bitrate: " << p->bitrate() << " kb/s\n"
                  << "  Audio codec: " << p->codecName() << '\n'
                  << "  Sample rate: " << p->sampleRate() << " Hz\n"
                  << "  Channels: " << p->channels() << '\n'
                  << "  Bits per sample: " << p->bitsPerSample() << '\n';
    }

    const auto properties = mkv.properties();
    for (const auto &[name, values] : properties)
        for (const auto &value : values)
            std::cout << "  Property " << name << ": " << value << '\n';

    if (const auto *tag = mkv.tag(false)) {
        for (const auto &item : tag->simpleTagsList()) {
            std::cout << "  Tag " << item.name() << " [target=" << item.targetTypeValue();
            if (item.trackUid()) std::cout << " track=" << item.trackUid();
            if (item.editionUid()) std::cout << " edition=" << item.editionUid();
            if (item.chapterUid()) std::cout << " chapter=" << item.chapterUid();
            if (item.attachmentUid()) std::cout << " attachment=" << item.attachmentUid();
            if (!item.language().isEmpty()) std::cout << " language=" << item.language();
            std::cout << " default=" << item.defaultLanguageFlag() << "]: ";
            if (item.type() == TagLib::Matroska::SimpleTag::BinaryType)
                std::cout << '<' << item.toByteVector().size() << " binary bytes>";
            else
                std::cout << item.toString();
            std::cout << '\n';
        }
    }

    if (const auto *chapters = mkv.chapters()) {
        for (const auto &edition : chapters->chapterEditionList()) {
            std::cout << "  Edition " << edition.uid() << " default=" << edition.isDefault()
                      << " ordered=" << edition.isOrdered() << '\n';
            for (const auto &chapter : edition.chapterList()) {
                std::cout << "    Chapter " << chapter.uid() << " start=" << chapter.timeStart()
                          << " ns end=" << chapter.timeEnd() << " ns hidden=" << chapter.isHidden() << '\n';
                for (const auto &display : chapter.displayList())
                    std::cout << "      [" << display.language() << "] " << display.string() << '\n';
            }
        }
    }

    if (const auto *attachments = mkv.attachments()) {
        for (const auto &file : attachments->attachedFileList()) {
            std::cout << "  Attachment " << file.uid() << ": " << file.fileName()
                      << " (" << file.mediaType() << ", " << file.data().size() << " bytes)";
            if (!file.description().isEmpty()) std::cout << " " << file.description();
            std::cout << '\n';
        }
    }
}

using SeenFiles = std::set<std::pair<dev_t, ino_t>>;

static bool checkFile(const fs::path &path, bool details, SeenFiles &seen) {
    struct stat info;
    if (::stat(path.c_str(), &info) == 0 && !seen.emplace(info.st_dev, info.st_ino).second)
        return true;

    Diagnostics diagnostics;
    TagLib::setDebugListener(&diagnostics);
    TagLib::FileStream stream(path.c_str(), true);
    CheckMkv::Measurements measurements;
    if (details) CheckMkv::current = &measurements;
    TagLib::Matroska::File mkv(&stream);
    CheckMkv::current = nullptr;
    bool valid = mkv.isValid();

    std::cout << (valid ? "VALID   " : "INVALID ")
              << path.c_str() << '\n';

    if (details) {
        if (!valid)
            std::cout << (stream.isOpen() ? "  File opened. TagLib rejected the Matroska data.\n"
                                          : "  Could not open file for reading.\n");
        std::cout << diagnostics.messages;
        printMeasurements(measurements);

        if (valid) {
            printDetails(mkv);
        } else if (stream.isOpen() && stream.length() > 512 * 1024) {
            // TagLib 2.3.2 limits Fast scans to 512 KiB and can skip cues.
            // Keep the original verdict even if this recovers metadata.
            TagLib::FileStream retry(path.c_str(), true);
            CheckMkv::Measurements retryMeasurements;
            CheckMkv::current = &retryMeasurements;
            TagLib::Matroska::File fast(&retry, true, TagLib::AudioProperties::Fast);
            CheckMkv::current = nullptr;
            printMeasurements(retryMeasurements, true);
            if (fast.isValid()) {
                std::cout << "  Partial metadata from TagLib's fast scan (512 KiB scan limit):\n";
                printDetails(fast);
            }
        }
    }
    TagLib::setDebugListener(nullptr);
    return valid;
}

struct Options {
    bool details = false;
    bool recursive = false;
    bool hidden = false;
};

static bool isHidden(const fs::path &path) {
    for (const auto &part : path) {
        const auto &name = part.native();
        if (!name.empty() && name.front() == '.' && name != "." && name != "..")
            return true;
    }
    return false;
}

static bool scanDirectory(const fs::path &dir, const Options &options, SeenFiles &seen) {
    bool valid = true;
    std::error_code error;
    fs::directory_iterator it(dir, error), end;
    for (; it != end; it.increment(error)) {
        const auto &path = it->path();
        if (!options.hidden && isHidden(path.filename())) continue;
        const auto status = it->symlink_status(error);
        if (error) {
            std::cerr << path.string() << ": " << error.message() << '\n';
            valid = false;
        } else if (options.recursive && fs::is_directory(status)) {
            if (!scanDirectory(path, options, seen)) valid = false;
        } else if (fs::is_regular_file(status)) {
            auto ext = path.extension().string();
            for (char &c : ext) c = std::tolower(static_cast<unsigned char>(c));
            if (ext == ".mkv" && !checkFile(path, options.details, seen)) valid = false;
        }
    }
    if (error) {
        std::cerr << dir.string() << ": " << error.message() << '\n';
        return false;
    }
    return valid;
}

int main(int argc, char **argv) {
    Options options;
    int first = 1;
    for (; first < argc; ++first) {
        const std::string_view arg = argv[first];
        if (arg == "--") {
            ++first;
            break;
        }
        if (arg == "-d" || arg == "--details") options.details = true;
        else if (arg == "--recursive") options.recursive = true;
        else if (arg == "--hidden") options.hidden = true;
        else break;
    }

    int result = 0;
    SeenFiles seen;
    for (int i = first; i < argc; ++i) {
        const fs::path path = argv[i];
        if (!options.hidden && isHidden(path)) continue;
        std::error_code error;
        if (fs::is_directory(path, error)) {
            if (!scanDirectory(path, options, seen)) result = 1;
        } else if (!checkFile(path, options.details, seen)) {
            result = 1;
        }
    }
    return result;
}
