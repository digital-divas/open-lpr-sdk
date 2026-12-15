// Desktop tests for the C API (lpr_c.h), run by CTest: `ctest --test-dir build --output-on-failure`.
// Each test is a separate CTest entry: `lpr_tests <test name>`.

#include "lpr_c.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#ifndef LPR_DATASET_DIR
#error "LPR_DATASET_DIR must point to dataset/"
#endif

// Plates of dataset/ recognized when the test was written. Raise it when the models get better;
// never lower it to make a change pass.
static const int MIN_DATASET_HITS = 8;

static int failures = 0;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++; \
        } \
    } while (0)

struct Frame {
    std::vector<uint8_t> bgr;
    int width = 0;
    int height = 0;
};

static bool load_bgr(const std::string& path, Frame& frame) {
    int channels = 0;
    unsigned char* rgb = stbi_load(path.c_str(), &frame.width, &frame.height, &channels, 3);
    if (rgb == nullptr) {
        return false;
    }
    frame.bgr.assign(rgb, rgb + frame.width * frame.height * 3);
    stbi_image_free(rgb);
    for (size_t i = 0; i < frame.bgr.size(); i += 3) {
        std::swap(frame.bgr[i], frame.bgr[i + 2]);
    }
    return true;
}

static std::vector<std::filesystem::path> dataset_images() {
    std::vector<std::filesystem::path> images;
    for (auto& entry : std::filesystem::directory_iterator(LPR_DATASET_DIR)) {
        auto ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (ext == ".jpg" || ext == ".jpeg" || ext == ".png") {
            images.push_back(entry.path());
        }
    }
    std::sort(images.begin(), images.end());
    return images;
}

// Every photo in dataset/ is named after its plate: the plate must be among the results.
static void test_dataset() {
    auto images = dataset_images();
    CHECK(!images.empty());

    LprEngineHandle* engine = lpr_create(0);
    CHECK(engine != nullptr);
    if (engine == nullptr) return;

    int hits = 0;
    for (auto& path : images) {
        std::string expected = path.stem().string();

        Frame frame;
        CHECK(load_bgr(path.string(), frame));

        LprDetection results[16];
        int count = lpr_process(engine, frame.bgr.data(), frame.width, frame.height, results, 16);
        CHECK(count >= 0 && count <= 16);

        bool found = false;
        std::printf("%s ->", expected.c_str());
        for (int i = 0; i < count; i++) {
            const LprDetection& d = results[i];
            std::printf(" %s:%.4f", d.plate, d.confidence);
            CHECK(d.confidence >= 0.f && d.confidence <= 1.f);
            CHECK(d.x1 >= 0 && d.y1 >= 0 && d.x2 <= frame.width && d.y2 <= frame.height);
            CHECK(std::strlen(d.plate) < sizeof(d.plate));
            if (expected == d.plate) found = true;
        }
        std::printf(" %s\n", found ? "OK" : "MISS");
        if (found) hits++;
    }

    std::printf("hits: %d/%zu (minimum %d)\n", hits, images.size(), MIN_DATASET_HITS);
    CHECK(hits >= MIN_DATASET_HITS);

    lpr_destroy(engine);
}

// Invalid input returns 0 results instead of crashing or reading out of bounds.
static void test_invalid_input() {
    LprEngineHandle* engine = lpr_create(0);
    CHECK(engine != nullptr);
    if (engine == nullptr) return;

    uint8_t pixel[3] = {0, 0, 0};
    LprDetection results[4];

    CHECK(lpr_process(nullptr, pixel, 1, 1, results, 4) == 0);
    CHECK(lpr_process(engine, nullptr, 1, 1, results, 4) == 0);
    CHECK(lpr_process(engine, pixel, 1, 1, nullptr, 4) == 0);
    CHECK(lpr_process(engine, pixel, 0, 1, results, 4) == 0);
    CHECK(lpr_process(engine, pixel, 1, 0, results, 4) == 0);
    CHECK(lpr_process(engine, pixel, -1, -1, results, 4) == 0);
    CHECK(lpr_process(engine, pixel, 1, 1, results, 0) == 0);
    CHECK(lpr_process(engine, pixel, 1, 1, results, -1) == 0);
    CHECK(lpr_process(engine, pixel, 100000, 1, results, 4) == 0);

    lpr_destroy(engine);
    lpr_destroy(nullptr);
}

// Frames with nothing in them, from 1x1 to a large black frame, return no plates.
static void test_empty_frames() {
    LprEngineHandle* engine = lpr_create(0);
    CHECK(engine != nullptr);
    if (engine == nullptr) return;

    LprDetection results[4];
    const int sizes[][2] = {{1, 1}, {2, 3}, {640, 480}, {480, 640}, {1920, 1080}};
    for (auto& size : sizes) {
        std::vector<uint8_t> black(size[0] * size[1] * 3, 0);
        CHECK(lpr_process(engine, black.data(), size[0], size[1], results, 4) == 0);

        std::vector<uint8_t> white(size[0] * size[1] * 3, 255);
        CHECK(lpr_process(engine, white.data(), size[0], size[1], results, 4) == 0);
    }

    lpr_destroy(engine);
}

// max_results limits how many results are written, and nothing past it is touched.
static void test_max_results() {
    auto images = dataset_images();
    CHECK(!images.empty());
    if (images.empty()) return;

    Frame frame;
    CHECK(load_bgr(images.front().string(), frame));

    LprEngineHandle* engine = lpr_create(0);
    CHECK(engine != nullptr);
    if (engine == nullptr) return;

    LprDetection results[2];
    std::memset(&results[1], 0x5A, sizeof(results[1]));
    int count = lpr_process(engine, frame.bgr.data(), frame.width, frame.height, results, 1);
    CHECK(count == 1);

    LprDetection untouched;
    std::memset(&untouched, 0x5A, sizeof(untouched));
    CHECK(std::memcmp(&results[1], &untouched, sizeof(untouched)) == 0);

    lpr_destroy(engine);
}

// Engines are independent: creating and destroying several does not break the ones left.
static void test_many_engines() {
    auto images = dataset_images();
    CHECK(!images.empty());
    if (images.empty()) return;

    Frame frame;
    CHECK(load_bgr(images.front().string(), frame));

    LprEngineHandle* kept = lpr_create(0);
    CHECK(kept != nullptr);
    if (kept == nullptr) return;

    for (int i = 0; i < 3; i++) {
        LprEngineHandle* other = lpr_create(0);
        CHECK(other != nullptr);
        lpr_destroy(other);
    }

    LprDetection results[4];
    CHECK(lpr_process(kept, frame.bgr.data(), frame.width, frame.height, results, 4) > 0);

    lpr_destroy(kept);
}

int main(int argc, char** argv) {
    const std::map<std::string, std::function<void()>> tests = {
        {"dataset", test_dataset},
        {"invalid_input", test_invalid_input},
        {"empty_frames", test_empty_frames},
        {"max_results", test_max_results},
        {"many_engines", test_many_engines},
    };

    if (argc != 2 || tests.find(argv[1]) == tests.end()) {
        std::fprintf(stderr, "Usage: %s <test>\nTests:", argv[0]);
        for (auto& t : tests) std::fprintf(stderr, " %s", t.first.c_str());
        std::fprintf(stderr, "\n");
        return 2;
    }

    tests.at(argv[1])();

    if (failures > 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
