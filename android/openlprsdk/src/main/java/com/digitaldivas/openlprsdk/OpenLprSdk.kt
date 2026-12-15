package com.digitaldivas.openlprsdk

import android.util.Log
import java.io.Closeable

data class LprDetection(
        val plate: String,
        val confidence: Float,
        val x1: Int,
        val y1: Int,
        val x2: Int,
        val y2: Int
)

/**
 * On-device plate recognition. [process] and [close] may be called from different threads: they are
 * synchronized, so closing never frees the native engine in the middle of a frame.
 */
class OpenLprSdk : Closeable {

    private var enginePtr: Long = 0
    private val TAG = "OpenLprSdk"

    init {
        Log.d(TAG, "Loading native libraries...")
        System.loadLibrary("openlpr_jni")
        System.loadLibrary("lpr_sdk_shared")
        Log.d(TAG, "Native libraries loaded")

        Log.d(TAG, "Initializing LPR engine...")
        enginePtr = nativeCreate()
        if (enginePtr == 0L) {
            throw IllegalStateException("Could not create the LPR engine, see the LPR_SDK log")
        }
        Log.d(TAG, "LPR engine initialized")
    }

    /** Frees the native engine. Calling it again does nothing. */
    @Synchronized
    override fun close() {
        if (enginePtr != 0L) {
            nativeDestroy(enginePtr)
            enginePtr = 0L
            Log.d(TAG, "LPR engine destroyed")
        }
    }

    /**
     * Recognizes plates in a BGR frame ([width] * [height] * 3 bytes). Returns no detections after
     * [close] or for a width or height <= 0; throws [IllegalArgumentException] when [frame] is smaller
     * than the size says.
     */
    @Synchronized
    fun process(frame: ByteArray, width: Int, height: Int): Array<LprDetection> {
        if (enginePtr == 0L) {
            return emptyArray()
        }
        return nativeProcess(enginePtr, frame, width, height)
    }

    private external fun nativeCreate(): Long

    private external fun nativeDestroy(ptr: Long)

    private external fun nativeProcess(
            ptr: Long,
            frame: ByteArray,
            width: Int,
            height: Int
    ): Array<LprDetection>
}
