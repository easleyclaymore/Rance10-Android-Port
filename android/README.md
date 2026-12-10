# Android build project

This directory contains the SDL3 Android Gradle project used for the
`v0.1.0-preview.3-android.1` APK.

## Prerequisites

- JDK 17
- Android SDK: platform 35, build-tools 35.0.0
- NDK `28.2.13676358`
- Gradle 8.12 (or the wrapper)
- SDL3 source checkout at `/opt/sdl3-src`

## Build

```sh
ln -sfn /opt/sdl3-src app/jni/SDL
export ANDROID_HOME=$HOME/Android/Sdk
export JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64
./gradlew :app:assembleDebug -PBUILD_WITH_CMAKE
```

The APK is produced at `app/build/outputs/apk/debug/app-debug.apk`.

## Notes

- Game data is not bundled; it must be placed under the app-private
  `files/rance10` directory on the device.
- `app/jni/SDL` is intentionally omitted and must be linked/copied from the
  matching SDL3 source tree.
