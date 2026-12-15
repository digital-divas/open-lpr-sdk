# open-lpr-sdk

High performance **on-device license plate recognition (LPR)** focused on **Brazilian / Mercosur plates**.

This project provides a lightweight SDK capable of detecting and recognizing Brazilian license plates directly on-device using modern deep learning models.

The SDK is designed to run on:

- iOS
- Android
- Linux
- macOS

without requiring cloud APIs.

## Features

- 🇧🇷 Optimized for **Brazilian / Mercosur license plates**
- 🚗 Supports **car and motorcycle plates**
- ⚡ Real-time performance on mobile devices
- 📦 Fully **on-device inference**
- 🧠 Uses modern deep learning models
- 🧩 C++ core with cross-platform support
- 🔌 Easy integration into iOS / Android apps

## Distribution

| Platform | Method |
|---|---|
| Android | AAR via Gradle download |
| iOS | Swift Package Manager |
| MacOS | Github Releases |
| Linux | Github Releases |
| Docker | Prebuilt HTTP API |

### Docker API

If you prefer to consume Open LPR as a standalone HTTP service instead of integrating the SDK directly, an official Docker image is available.

Repository:

👉 <https://github.com/digital-divas/open-lpr-api>

Run locally:

```sh
docker run -p 3000:3000 ezequielmr94/open-lpr-api
```

The API will be available at:

<http://localhost:3000>

Example request:

```sh
curl \
  -X POST \
  -F "file=@vehicle.jpg" \
  http://localhost:3000/detect
```

Example response:

```json
[
  {
    "plate": "ABC1234",
    "confidence": 0.98,
    "x1": 120,
    "y1": 220,
    "x2": 290,
    "y2": 265
  }
]
```

The Docker API internally uses the same Open LPR SDK distributed by this repository.

## Installation

### Android (Gradle)

The SDK is automatically downloaded during build time.

1. Add to your build.gradle (app)

    ```gradle
    def lprSdkVersion = "1.0.11"
    // SHA-256 of open-lpr-sdk-android-<version>.aar, shown on the release page.
    def lprSdkSha256 = "<sha256 of the release AAR>"
    def lprSdkFile = file("$projectDir/libs/open-lpr-sdk-android-${lprSdkVersion}.aar")

    def sha256Of = { File f ->
        def digest = java.security.MessageDigest.getInstance("SHA-256")
        f.eachByte(1 << 16) { byte[] buffer, int length -> digest.update(buffer, 0, length) }
        digest.digest().encodeHex().toString()
    }

    tasks.register("downloadLprSdk") {
        outputs.file(lprSdkFile)
        doLast {
            if (lprSdkFile.exists() && sha256Of(lprSdkFile) == lprSdkSha256) {
                return
            }

            def url = "https://github.com/digital-divas/open-lpr-sdk/releases/download/v${lprSdkVersion}/open-lpr-sdk-android-${lprSdkVersion}.aar"

            println("Downloading OpenLPR SDK ${lprSdkVersion}...")

            lprSdkFile.parentFile.mkdirs()

            new URL(url).withInputStream { input ->
                lprSdkFile.withOutputStream { output ->
                    output << input
                }
            }

            if (sha256Of(lprSdkFile) != lprSdkSha256) {
                lprSdkFile.delete()
                throw new GradleException("OpenLPR SDK ${lprSdkVersion}: unexpected SHA-256")
            }
        }
    }

    preBuild.dependsOn(downloadLprSdk)

    dependencies {
        implementation files(lprSdkFile)
    }
    ```

2. Usage in Kotlin

    ```kotlin
    import com.digitaldivas.openlprsdk.OpenLprSdk

    class MyDetector {

        private val sdk = OpenLprSdk()

        // frame: BGR, 3 bytes per pixel (width * height * 3 bytes)
        fun process(frame: ByteArray, width: Int, height: Int) {
            val detections = sdk.process(frame, width, height)
        }

        fun stop() {
            sdk.close()
        }

    }
    ```

    `process` and `close` can be called from different threads. After `close`, `process` returns no
    detections. A `frame` smaller than `width * height * 3` throws `IllegalArgumentException`.

### iOS (Swift Package Manager)

1. In Xcode

    ```code
    File → Add Package Dependencies...
    ```

    Paste the repository URL:

    ```code
    https://github.com/digital-divas/open-lpr-sdk-ios
    ```

2. Choose version

    Recommended:

    ```code
    Up to Next Major Version
    ```

3. Usage in Swift

    ```swift
    // use 1 if you want to see verbose logs (timing logs)
    let sdk = lpr_create(0)

    let maxResults: Int32 = 16
    var detections = [LprDetection](repeating: LprDetection(), count: Int(maxResults))

    let count = frame.withUnsafeBufferPointer { framePtr in
      detections.withUnsafeMutableBufferPointer { resultsPtr in
        lpr_process(sdk, framePtr.baseAddress, Int32(width), Int32(height), resultsPtr.baseAddress, maxResults)
      }
    }

    if (count == 0) {
      logger.debug("None plate detected by OpenLpr")
      return nil
    }
    
    logger.debug("detections found: \(count)")
    
    let d = detections[0]

    let plate = withUnsafePointer(to: &detections[0].plate) {
        $0.withMemoryRebound(to: CChar.self, capacity: 16) {
            String(cString: $0)
        }
    }
    ```

## MacOS Usage

After downloading the SDK package, you should have a structure like this:

```

lib/
  open_lpr
  liblpr_sdk_shared.dylib
  libonnxruntime.1.23.2.dylib

```

### Running the binary

Navigate to the `lib` folder and run:

```bash
./open_lpr <image_path>
```

#### ⚠️ Fixing dynamic library loading (first run)

If you downloaded the prebuilt binaries, macOS may fail to locate the shared libraries and show an error like:

```code
Library not loaded: @rpath/liblpr_sdk_shared.dylib
```

To fix this, run:

```bash
install_name_tool -add_rpath "@loader_path" open_lpr
```

This tells the executable to look for .dylib files in the same directory.

#### ⚠️ macOS Security Warning (Gatekeeper)

macOS may block the execution of the .dylib files with a message saying they are from an unidentified developer.

To allow them:

1. Open System Settings
2. Go to Privacy & Security
3. Scroll down to the Security section
4. You should see a message about blocked files (e.g. liblpr_sdk_shared.dylib)
5. Click “Allow Anyway”
6. Try running the binary again

**Alternative (quick workaround)**

You can remove the quarantine flag from all files with:

```bash
xattr -rd com.apple.quarantine .
```

### Notes

- ONNX models are embedded into the binary
- No external model download is required
- CPU-only (no GPU dependency)

## Tests

Desktop (macOS arm64 or Linux x64), after exporting the models with `export_models.py`:

```sh
./build.sh
ctest --test-dir build --output-on-failure
```

Android, with a device or emulator connected and the native libraries built by `build-android.sh`:

```sh
cd android
./gradlew :openlprsdk:connectedDebugAndroidTest
```

Both run the SDK on the photos in `dataset/`, each named after its plate, and check invalid input. Pull
requests run them in CI (`.github/workflows/tests.yml`).

## Releasing

Every push to `main` runs the **Build & Release** workflow (`.github/workflows/release.yml`) and publishes a
prerelease named `Build 0.0.0 (#<run>)`, tag `build-<run>`, with the artifacts built as version `0.0.0`. Use it to
test a change before releasing a version.

To release version `X.Y.Z`:

1. With the changes merged into `main`, create and push the tag `vX.Y.Z` on it:

    ```sh
    git checkout main && git pull
    git tag vX.Y.Z
    git push origin vX.Y.Z
    ```

    The workflow builds every platform and publishes the release `Release vX.Y.Z` with:

    - `open-lpr-sdk-android-X.Y.Z.aar`
    - `LprSdk.xcframework.zip`
    - `open-lpr-sdk-linux-x64-X.Y.Z.tgz`
    - `open-lpr-sdk-osx-arm64-X.Y.Z.tgz`

2. Update the Swift package in [open-lpr-sdk-ios](https://github.com/digital-divas/open-lpr-sdk-ios), which only
   points to the XCFramework of this release:

    - in `Package.swift`, set `url` to
      `https://github.com/digital-divas/open-lpr-sdk/releases/download/vX.Y.Z/LprSdk.xcframework.zip` and `checksum` to
      the SHA-256 of that zip (`shasum -a 256 LprSdk.xcframework.zip`, the same value as
      `swift package compute-checksum`, also printed as `CHECKSUM=` in the log of the `build-ios` job);
    - commit it as `Update LprSdk to version X.Y.Z`;
    - create the tag `X.Y.Z` (without the `v`) and a release with the same name. Swift Package Manager resolves
      versions from these tags.

3. Apps that pin the AAR by SHA-256, as in the Gradle snippet above, take the new version together with the SHA-256
   of `open-lpr-sdk-android-X.Y.Z.aar` (`shasum -a 256 open-lpr-sdk-android-X.Y.Z.aar`).

## How it works

_The models used by the sdk were generated using the script `export_models.py`._

The pipeline consists of three neural networks:

- Vehicle detector - [YOLO11n](https://docs.ultralytics.com/models/yolo11/) (COCO), to crop each vehicle before looking for its plate
- Plate Detector - [YOLOv11x: Detecção de Placas Brasileiras](https://huggingface.co/wh0am-i/yolov11x-BrPlate) by `wh0am-i`.
- Plate OCR - [fast-plate-ocr](https://github.com/ankandrew/fast-plate-ocr) by `ankandrew`
