plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

android {
    namespace = "com.icalchemy.rpdsp.sample"
    compileSdk = 36
    ndkVersion = "27.1.12297006"

    defaultConfig {
        applicationId = "com.icalchemy.rpdsp.sample"
        minSdk = 29
        targetSdk = 36
        ndk {
            abiFilters += if (providers.gradleProperty("emulator").orNull == "true") "x86_64" else "arm64-v8a"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation(project(":android-library"))
}
