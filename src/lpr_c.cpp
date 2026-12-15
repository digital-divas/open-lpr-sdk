#include "lpr_c.h"
#include "lpr.h"

#include <cstdio>
#include <cstring>
#include <exception>

#ifdef __ANDROID__
#include <android/log.h>
#define LPR_C_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "LPR_SDK", __VA_ARGS__)
#else
#define LPR_C_LOGE(...) do { std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
#endif

struct LprEngineHandle {
    LprEngine engine;
};

// Larger frames are rejected: width * height * 3 must fit in an int and a camera frame is never this big.
static const int MAX_FRAME_SIDE = 16384;

// C callers (JNI, Swift, ctypes, ffi) cannot catch C++ exceptions: one thrown through these functions
// ends the process (std::terminate). Every entry point catches them and reports a failure instead.

LprEngineHandle* lpr_create(int verbose) {
    try {
        return new LprEngineHandle{
            LprEngine(verbose != 0)
        };
    } catch (const std::exception& e) {
        LPR_C_LOGE("lpr_create failed: %s", e.what());
    } catch (...) {
        LPR_C_LOGE("lpr_create failed");
    }
    return nullptr;
}

void lpr_destroy(LprEngineHandle* engine) {

    delete engine;
}

int lpr_process(
    LprEngineHandle* engine,
    const uint8_t* frame,
    int width,
    int height,
    LprDetection* out_results,
    int max_results
) {
    if (engine == nullptr || frame == nullptr || out_results == nullptr || max_results <= 0) {
        return 0;
    }
    if (width <= 0 || height <= 0 || width > MAX_FRAME_SIDE || height > MAX_FRAME_SIDE) {
        return 0;
    }

    try {
        auto results = engine->engine.process(frame, width, height);

        int count = 0;

        for (auto& r : results) {

            if (count >= max_results)
                break;

            std::strncpy(out_results[count].plate, r.plate.c_str(), 15);
            out_results[count].plate[15] = '\0';

            out_results[count].confidence = r.confidence;

            out_results[count].x1 = r.x1;
            out_results[count].y1 = r.y1;
            out_results[count].x2 = r.x2;
            out_results[count].y2 = r.y2;

            count++;
        }

        return count;
    } catch (const std::exception& e) {
        LPR_C_LOGE("lpr_process failed: %s", e.what());
    } catch (...) {
        LPR_C_LOGE("lpr_process failed");
    }
    return 0;
}
