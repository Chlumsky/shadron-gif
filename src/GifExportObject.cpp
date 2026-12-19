
#include "GifExportObject.h"

#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <gif_lib.h>
#include "open-utf8.h"
#include "quantize.h"

// Frame delays below 2 centiseconds are displayed as 10 centiseconds by web browsers
#define MIN_FRAME_DELAY 2

struct GifExportObject::GifExportData {
    GifFileType *gif;
    unsigned char *indexedBitmap;
    int w, h;
    uint32_t palette[256];
    int paletteSize;
};

static bool writeLoopExtension(GifFileType *gif) {
    static const unsigned char applicationId[] = { 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0' };
    static const unsigned char loopSubBlock[] = { 0x01, 0x00, 0x00 }; // loop count = 0 (infinite)
    return (
        EGifPutExtensionLeader(gif, APPLICATION_EXT_FUNC_CODE) == GIF_OK &&
        EGifPutExtensionBlock(gif, sizeof(applicationId), applicationId) == GIF_OK &&
        EGifPutExtensionBlock(gif, sizeof(loopSubBlock), loopSubBlock) == GIF_OK &&
        EGifPutExtensionTrailer(gif) == GIF_OK
    );
}

GifExportObject::GifExportObject(int sourceId, bool animated, const std::string &filename, int framerateExpr, int durationExpr, int repeatExpr, float framerate, float duration, bool repeat) : LogicalObject(std::string()), data(new GifExportData), sourceId(sourceId), filename(filename), framerateExpr(framerateExpr), durationExpr(durationExpr), repeatExpr(repeatExpr), framerate(framerate), duration(duration), repeat(repeat) {
    if (animated)
        frameCount = (int) ceilf(framerate*duration);
    else
        frameCount = 1;
    frameDuration = framerate > 0.f ? 1.f/framerate : 0.f;
    step = -1;
    data->gif = nullptr;
    data->indexedBitmap = nullptr;
    data->w = 0, data->h = 0;
    memset(data->palette, 0, sizeof(data->palette));
    data->paletteSize = 0;
}

GifExportObject::~GifExportObject() {
    finishExport();
    free(data->indexedBitmap);
    delete data;
}

GifExportObject *GifExportObject::reconfigure(int sourceId, bool animated, const std::string &filename, int framerateExpr, int durationExpr, int repeatExpr, float framerate, float duration, bool repeat) {
    return nullptr;
}

int GifExportObject::setExpressionValue(int exprId, int type, const void *value) {
    int result = 0;
    if (exprId == framerateExpr && type == TYPE_FLOAT) {
        framerate = *static_cast<const float *>(value);
        if (framerate < 0.f)
            framerate = 0.f;
        frameCount = (int) ceilf(framerate*duration);
        frameDuration = framerate > 0.f ? 1.f/framerate : 0.f;
        result = 1;
    }
    if (exprId == durationExpr && type == TYPE_FLOAT) {
        duration = *static_cast<const float *>(value);
        if (duration < 0.f)
            duration = 0.f;
        frameCount = (int) ceilf(framerate*duration);
        result = 1;
    }
    if (exprId == repeatExpr && type == TYPE_BOOL) {
        repeat = *static_cast<const int *>(value) != 0;
        result = 1;
    }
    return result;
}

int GifExportObject::offerSource(void *&pixelBuffer, int sourceId, int width, int height) {
    return sourceId == this->sourceId;
}

void GifExportObject::setSourcePixels(int sourceId, const void *pixels, int width, int height) {
    if (sourceId == this->sourceId && step >= 0) {
        if (step == 0) {
            free(data->indexedBitmap);
            data->indexedBitmap = static_cast<unsigned char *>(malloc(width*height));
            data->w = width, data->h = height;
            data->paletteSize = 0;
        }
        int colorCount = 256;
        if (data->indexedBitmap && width == data->w && height == data->h && quantize(data->indexedBitmap, data->palette, pixels, width, height, colorCount, true)) {
            int ceiledCount = 256;
            while ((ceiledCount>>1) >= colorCount && ceiledCount > 2)
                ceiledCount >>= 1;
            memset(data->palette+colorCount, 0, (ceiledCount-colorCount)*sizeof(*data->palette));
            data->paletteSize = ceiledCount;
        }
    }
}

bool GifExportObject::startExport() {
    if (frameCount <= 0)
        return false;
    step = -1;
    // Prevents the last frame of a previous export from being written if no pixels are received for the first frame
    data->paletteSize = 0;
    return true;
}

void GifExportObject::finishExport() {
    if (data->gif) {
        // The export has not been completed - discard the incomplete output file
        EGifCloseFile(data->gif, nullptr);
        data->gif = nullptr;
        deleteFileUtf8(filename.c_str());
    }
}

int GifExportObject::getExportStepCount() const {
    return frameCount;
}

std::string GifExportObject::getExportFilename() const {
    return filename;
}

bool GifExportObject::prepareExportStep(int step, float &time, float &deltaTime) {
    time = framerate > 0.f ? step/framerate : 0.f;
    deltaTime = frameDuration;
    this->step = step;
    return true;
}

int GifExportObject::frameDelay(int step) const {
    if (framerate <= 0.f)
        return 0;
    // Computed from the absolute frame times so that rounding errors do not accumulate
    int delay = (int) floor(100.0*(step+1)/framerate+.5)-(int) floor(100.0*step/framerate+.5);
    return delay > MIN_FRAME_DELAY ? delay : MIN_FRAME_DELAY;
}

bool GifExportObject::openOutputFile() {
    int fd = openUtf8(filename.c_str(), O_WRONLY|O_CREAT|O_TRUNC, S_IREAD|S_IWRITE);
    if (fd == -1)
        return false;
    if (!(data->gif = EGifOpenFileHandle(fd, nullptr))) {
        closeFileHandle(fd);
        deleteFileUtf8(filename.c_str());
        return false;
    }
    data->gif->AspectByte = 0;
    EGifSetGifVersion(data->gif, true);
    // Frames are written as they are exported, so the output file is completed by exportStep for the last frame or discarded by finishExport
    return EGifPutScreenDesc(data->gif, data->w, data->h, 8, 0, nullptr) == GIF_OK && (!repeat || writeLoopExtension(data->gif));
}

bool GifExportObject::exportStep(int step) {
    if (!data->indexedBitmap || !data->paletteSize)
        return false;
    if (step == 0 && !openOutputFile())
        return false;
    if (!data->gif)
        return false;

    GraphicsControlBlock gcb;
    gcb.DisposalMode = DISPOSE_BACKGROUND;
    gcb.UserInputFlag = false;
    gcb.DelayTime = frameDelay(step);
    gcb.TransparentColor = NO_TRANSPARENT_COLOR;
    GifColorType colors[256];
    for (int i = 0; i < data->paletteSize; ++i) {
        colors[i].Red = GifByteType(data->palette[i]&0xff);
        colors[i].Green = GifByteType(data->palette[i]>>8&0xff);
        colors[i].Blue = GifByteType(data->palette[i]>>16&0xff);
        if (gcb.TransparentColor == NO_TRANSPARENT_COLOR && !(data->palette[i]&0xff000000))
            gcb.TransparentColor = i;
    }
    GifByteType gcbExtension[4];
    EGifGCBToExtension(&gcb, gcbExtension);
    if (EGifPutExtension(data->gif, GRAPHICS_EXT_FUNC_CODE, sizeof(gcbExtension), gcbExtension) != GIF_OK)
        return false;

    ColorMapObject *colorMap = GifMakeMapObject(data->paletteSize, colors);
    if (!colorMap)
        return false;
    bool success = EGifPutImageDesc(data->gif, 0, 0, data->w, data->h, false, colorMap) == GIF_OK;
    GifFreeMapObject(colorMap);
    // Rows are stored bottom to top
    for (int y = data->h-1; success && y >= 0; --y)
        success = EGifPutLine(data->gif, data->indexedBitmap+y*data->w, data->w) == GIF_OK;
    if (!success)
        return false;

    if (step == frameCount-1) {
        GifFileType *gif = data->gif;
        data->gif = nullptr;
        if (EGifCloseFile(gif, nullptr) != GIF_OK) {
            deleteFileUtf8(filename.c_str());
            return false;
        }
    }
    return true;
}
