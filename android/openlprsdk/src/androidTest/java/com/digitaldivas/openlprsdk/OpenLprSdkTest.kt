package com.digitaldivas.openlprsdk

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.Log
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class OpenLprSdkTest {

    private val TAG = "OpenLprSdkTest"

    private class Frame(val bgr: ByteArray, val width: Int, val height: Int)

    /** Loads a photo from dataset/ as BGR, the format OpenLprSdk.process expects. */
    private fun loadBgr(name: String): Frame {
        val assets = InstrumentationRegistry.getInstrumentation().context.assets
        val bitmap = assets.open(name).use { input ->
            BitmapFactory.decodeStream(input, null, BitmapFactory.Options().apply {
                inPreferredConfig = Bitmap.Config.ARGB_8888
            })
        } ?: throw AssertionError("Could not decode $name")

        val width = bitmap.width
        val height = bitmap.height
        val pixels = IntArray(width * height)
        bitmap.getPixels(pixels, 0, width, 0, 0, width, height)
        bitmap.recycle()

        val bgr = ByteArray(width * height * 3)
        for (i in pixels.indices) {
            val p = pixels[i]
            bgr[i * 3] = (p and 0xFF).toByte()
            bgr[i * 3 + 1] = ((p shr 8) and 0xFF).toByte()
            bgr[i * 3 + 2] = ((p shr 16) and 0xFF).toByte()
        }
        return Frame(bgr, width, height)
    }

    private fun datasetImages(): List<String> {
        val assets = InstrumentationRegistry.getInstrumentation().context.assets
        return (assets.list("") ?: emptyArray()).filter { it.endsWith(".jpg") }.sorted()
    }

    @Test
    fun recognizesTheDatasetPlates() {
        val images = datasetImages()
        assertTrue("dataset/ has no photos", images.isNotEmpty())

        OpenLprSdk().use { sdk ->
            var hits = 0
            for (name in images) {
                val expected = name.removeSuffix(".jpg")
                val frame = loadBgr(name)
                val detections = sdk.process(frame.bgr, frame.width, frame.height)

                for (d in detections) {
                    assertTrue("confidence out of [0, 1]: $d", d.confidence in 0f..1f)
                    assertTrue("box outside the frame: $d",
                            d.x1 >= 0 && d.y1 >= 0 && d.x2 <= frame.width && d.y2 <= frame.height)
                }

                val found = detections.any { it.plate == expected }
                if (found) hits++
                Log.i(TAG, "RESULT $expected -> ${detections.joinToString { "${it.plate}:${it.confidence}" }} ${if (found) "OK" else "MISS"}")
            }
            Log.i(TAG, "HITS $hits/${images.size}")
            assertTrue("only $hits of ${images.size} plates recognized, expected at least $MIN_HITS",
                    hits >= MIN_HITS)
        }
    }

    @Test
    fun closeTwiceAndProcessAfterCloseDoNotCrash() {
        val sdk = OpenLprSdk()
        sdk.close()
        sdk.close()
        val frame = ByteArray(64 * 64 * 3)
        assertEquals(0, sdk.process(frame, 64, 64).size)
    }

    @Test
    fun invalidSizesReturnNoDetections() {
        OpenLprSdk().use { sdk ->
            val frame = ByteArray(3)
            assertArrayEquals(emptyArray<LprDetection>(), sdk.process(frame, 0, 1))
            assertArrayEquals(emptyArray<LprDetection>(), sdk.process(frame, 1, 0))
            assertArrayEquals(emptyArray<LprDetection>(), sdk.process(frame, -1, -1))
            assertEquals(0, sdk.process(frame, 1, 1).size)
        }
    }

    @Test
    fun blackFrameHasNoDetections() {
        OpenLprSdk().use { sdk ->
            assertEquals(0, sdk.process(ByteArray(640 * 480 * 3), 640, 480).size)
        }
    }

    @Test
    fun frameSmallerThanItsSizeIsRejected() {
        OpenLprSdk().use { sdk ->
            try {
                sdk.process(ByteArray(10), 640, 480)
                fail("expected IllegalArgumentException")
            } catch (expected: IllegalArgumentException) {
            }
        }
    }

    companion object {
        // Plates of dataset/ recognized on the emulator when the test was written; raise it when the
        // models get better, never lower it to make a change pass.
        private const val MIN_HITS = 8
    }
}
