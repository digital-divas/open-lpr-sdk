#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
#define LPR_API __declspec(dllexport)
#else
#define LPR_API __attribute__((visibility("default")))
#endif

typedef struct {

    char plate[16];
    float confidence;

    int x1;
    int y1;
    int x2;
    int y2;

} LprDetection;

typedef struct LprEngineHandle LprEngineHandle;

// Returns NULL when the engine cannot be created (for example, a model fails to load).
LPR_API LprEngineHandle* lpr_create(int verbose);

LPR_API void lpr_destroy(LprEngineHandle* engine);

// frame: BGR, 3 bytes per pixel, width * height * 3 bytes. Returns how many results were written to
// out_results (at most max_results). Returns 0 for a NULL engine, frame or out_results, max_results <= 0,
// width or height <= 0 or above 16384, and when processing fails.
LPR_API int lpr_process(
    LprEngineHandle* engine,
    const uint8_t* frame,
    int width,
    int height,
    LprDetection* out_results,
    int max_results
);

#ifdef __cplusplus
}
#endif