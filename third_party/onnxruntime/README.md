# onnxruntime

Android: version 1.32.0. Desktop and iOS: version 1.23.2.

Android uses 1.32.0 because the 1.23.2 KleidiAI convolution kernel needs SME2 but was enabled on any CPU with SME. On a Snapdragon 8 Elite Gen 5 (SME without SME2) it crashed the app with SIGILL on the first frame. From 1.32.0 on, onnxruntime picks the SME or the SME2 kernel by what the CPU reports.

android (libonnxruntime.so and headers from the AAR):
<https://repo1.maven.org/maven2/com/microsoft/onnxruntime/onnxruntime-android/1.32.0/>
(onnxruntime-android-1.32.0.aar, SHA-1 e66a7eab2d1ce3118eb0cfb75ef190c2f4a83024)

mac os(arm) and linux(x64) versions were downloaded here:
<https://github.com/microsoft/onnxruntime/releases/tag/v1.23.2>

ios:
<https://huggingface.co/xybrid-ai/ios-onnxruntime/blob/main/1.23.2/onnxruntime.xcframework.tar.bz2>
