# The native library finds these by name (JNI): an app built with R8/ProGuard must not rename or remove them.
-keep class com.digitaldivas.openlprsdk.LprDetection { *; }
-keepclasseswithmembernames class com.digitaldivas.openlprsdk.OpenLprSdk {
    native <methods>;
}
