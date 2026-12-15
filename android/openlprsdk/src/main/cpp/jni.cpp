#include <jni.h>
#include "lpr_c.h"

#include <cstdint>

// LprDetection class and constructor, looked up once when the library loads instead of on every frame.
static jclass gDetectionClass = nullptr;
static jmethodID gDetectionCtor = nullptr;

extern "C"
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    JNIEnv* env = nullptr;
    if (vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }

    jclass local = env->FindClass("com/digitaldivas/openlprsdk/LprDetection");
    if (local == nullptr) {
        return JNI_ERR;
    }
    gDetectionClass = reinterpret_cast<jclass>(env->NewGlobalRef(local));
    env->DeleteLocalRef(local);

    gDetectionCtor = env->GetMethodID(gDetectionClass, "<init>", "(Ljava/lang/String;FIIII)V");
    if (gDetectionCtor == nullptr) {
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

static jobjectArray emptyResult(JNIEnv* env) {
    return env->NewObjectArray(0, gDetectionClass, nullptr);
}

extern "C"
JNIEXPORT jlong JNICALL
Java_com_digitaldivas_openlprsdk_OpenLprSdk_nativeCreate(
        JNIEnv* env,
        jobject thiz) {

    // NULL (0) when the engine cannot be created; OpenLprSdk turns it into an exception.
    LprEngineHandle* engine = lpr_create(0);

    return reinterpret_cast<jlong>(engine);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_digitaldivas_openlprsdk_OpenLprSdk_nativeDestroy(
        JNIEnv* env,
        jobject thiz,
        jlong ptr) {

    LprEngineHandle* engine =
        reinterpret_cast<LprEngineHandle*>(ptr);

    lpr_destroy(engine);
}

extern "C"
JNIEXPORT jobjectArray JNICALL
Java_com_digitaldivas_openlprsdk_OpenLprSdk_nativeProcess(
        JNIEnv* env,
        jobject thiz,
        jlong ptr,
        jbyteArray frame,
        jint width,
        jint height) {

    LprEngineHandle* engine =
        reinterpret_cast<LprEngineHandle*>(ptr);

    if (engine == nullptr || frame == nullptr || width <= 0 || height <= 0) {
        return emptyResult(env);
    }

    // The engine reads width * height * 3 bytes (BGR): a smaller array would be read past its end.
    const int64_t expected = static_cast<int64_t>(width) * height * 3;
    if (env->GetArrayLength(frame) < expected) {
        jclass iae = env->FindClass("java/lang/IllegalArgumentException");
        env->ThrowNew(iae, "frame is smaller than width * height * 3 (BGR)");
        return nullptr;
    }

    jbyte* frameData = env->GetByteArrayElements(frame, nullptr);
    if (frameData == nullptr) {
        return nullptr; // OutOfMemoryError pending
    }

    const int MAX_RESULTS = 16;
    LprDetection results[MAX_RESULTS];

    int count = lpr_process(
        engine,
        reinterpret_cast<uint8_t*>(frameData),
        width,
        height,
        results,
        MAX_RESULTS
    );

    // JNI_ABORT: the frame was only read, so there is nothing to copy back.
    env->ReleaseByteArrayElements(frame, frameData, JNI_ABORT);

    jobjectArray arr =
        env->NewObjectArray(count, gDetectionClass, nullptr);
    if (arr == nullptr) {
        return nullptr; // OutOfMemoryError pending
    }

    for (int i = 0; i < count; i++) {

        jstring plate = env->NewStringUTF(results[i].plate);

        jobject obj = env->NewObject(
            gDetectionClass,
            gDetectionCtor,
            plate,
            results[i].confidence,
            results[i].x1,
            results[i].y1,
            results[i].x2,
            results[i].y2
        );

        env->SetObjectArrayElement(arr, i, obj);

        env->DeleteLocalRef(obj);
        env->DeleteLocalRef(plate);
    }

    return arr;
}
