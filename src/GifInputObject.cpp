
#include "GifInputObject.h"

#include <cmath>
#include <algorithm>

#define EASY_GIF_READER_IMPLEMENTATION
#define EASY_GIF_READER_BOTTOM_TO_TOP_ROWS // Shadron expects bitmap rows in bottom-to-top order
#include <EasyGifReader/EasyGifReader.h>

GifInputObject::GifInputObject(const std::string &name, const std::string &filename) : LogicalObject(name), curFrameIndex(-1), frameFresh(false), prepared(false), forceRepeat(false), initialFilename(filename), realTimePosition(0) { }

GifInputObject::~GifInputObject() { }

GifInputObject *GifInputObject::reconfigure(const std::string &filename) {
    // A changed filename only takes effect on hard reset, so that a file loaded by the user is not replaced
    initialFilename = filename;
    return this;
}

bool GifInputObject::prepare(int &width, int &height, bool hardReset, bool repeat) {
    forceRepeat = repeat;
    if (!prepared || hardReset) {
        if (initialFilename.empty() || loadFile(initialFilename.c_str()) != LoadResult::OK)
            unloadFile();
    }
    prepared = true;
    return getSize(width, height);
}

bool GifInputObject::getSize(int &width, int &height) const {
    if (!frameEndTimes.empty()) {
        width = gif.width();
        height = gif.height();
    } else {
        width = 0;
        height = 0;
    }
    return true;
}

bool GifInputObject::acceptsFiles() const {
    return true;
}

GifInputObject::LoadResult GifInputObject::loadFile(const char *filename) {
    if (!filename) {
        if (initialFilename.empty())
            return LoadResult::IO_ERROR;
        filename = initialFilename.c_str();
    }
    try {
        EasyGifReader newGif = EasyGifReader::openFile(filename);
        if (newGif.width() <= 0 || newGif.height() <= 0 || newGif.frameCount() <= 0)
            return LoadResult::FORMAT_ERROR;
        // Decode all frames once to determine their timing and to validate them
        EasyGifReader::FrameIterator newFrame;
        std::vector<int> newFrameEndTimes;
        newFrameEndTimes.reserve(newGif.frameCount());
        int endTime = 0;
        try {
            EasyGifReader::FrameIterator end = newGif.end();
            for (newFrame = newGif.begin(); newFrame != end; ++newFrame) {
                endTime += newFrame->duration().centiseconds;
                newFrameEndTimes.push_back(endTime);
            }
        } catch (EasyGifReader::Error) {
            // If a frame is defective, only the frames preceding it are kept
            if (newFrameEndTimes.empty())
                throw;
        }
        gif = std::move(newGif);
        frame = std::move(newFrame);
        frameEndTimes = std::move(newFrameEndTimes);
        curFrameIndex = -1;
        frameFresh = false;
        realTimePosition = 0;
        return LoadResult::OK;
    } catch (EasyGifReader::Error error) {
        switch (error) {
            case EasyGifReader::Error::OPEN_FAILED:
            case EasyGifReader::Error::READ_FAILED:
            case EasyGifReader::Error::INVALID_FILENAME:
            case EasyGifReader::Error::CLOSE_FAILED:
            case EasyGifReader::Error::NOT_READABLE:
            case EasyGifReader::Error::OUT_OF_MEMORY:
                return LoadResult::IO_ERROR;
            default:
                return LoadResult::FORMAT_ERROR;
        }
    } catch (...) {
        return LoadResult::IO_ERROR;
    }
}

void GifInputObject::unloadFile() {
    frame = EasyGifReader::FrameIterator();
    gif = EasyGifReader();
    frameEndTimes.clear();
    curFrameIndex = -1;
    frameFresh = false;
    realTimePosition = 0;
}

bool GifInputObject::restart() {
    if (frameEndTimes.empty())
        return false;
    realTimePosition = 0;
    // Forces the first frame to be decoded and returned again
    curFrameIndex = -1;
    return true;
}

bool GifInputObject::pixelsReady() const {
    return !frameEndTimes.empty();
}

int GifInputObject::frameAt(double time) const {
    if (!(time > 0))
        return 0;
    int totalDuration = frameEndTimes.back();
    if (time >= totalDuration) {
        // If Shadron's repeat modifier is enabled, the animation repeats infinitely,
        // otherwise, it is played as many times as specified by the GIF file (0 = infinitely)
        int playCount = forceRepeat ? 0 : gif.repeatCount();
        if (playCount > 0 && time >= (double) playCount*totalDuration)
            return (int) frameEndTimes.size()-1;
        time = fmod(time, (double) totalDuration);
    }
    int frameIndex = int(std::upper_bound(frameEndTimes.begin(), frameEndTimes.end(), time)-frameEndTimes.begin());
    return std::min(frameIndex, (int) frameEndTimes.size()-1);
}

void GifInputObject::seekFrame(int frameIndex) {
    if (frameIndex == curFrameIndex)
        return;
    // Frames can only be decoded sequentially
    if (curFrameIndex < 0 || frameIndex < curFrameIndex) {
        curFrameIndex = -1;
        frame.rewind();
        curFrameIndex = 0;
    }
    while (curFrameIndex < frameIndex) {
        ++frame;
        ++curFrameIndex;
    }
    frameFresh = true;
}

const void *GifInputObject::fetchPixels(float time, float deltaTime, bool realTime, int width, int height) {
    if (frameEndTimes.empty() || width != gif.width() || height != gif.height())
        return nullptr;
    double position = (double) time;
    if (realTime) {
        // In real-time mode, the animation advances by deltaTime
        if (time == 0.f)
            realTimePosition = 0;
        else
            realTimePosition += (double) deltaTime;
        position = realTimePosition;
    }
    try {
        seekFrame(frameAt(100.*position));
    } catch (EasyGifReader::Error) {
        curFrameIndex = -1;
        return nullptr;
    }
    if (frameFresh) {
        frameFresh = false;
        return frame->pixels();
    }
    return nullptr;
}
