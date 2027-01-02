plugins {
    id("com.android.application") version "9.5.3"
}

// The probe has its own application ID, no guest assets and no native libraries.
// Share only the two offline importer classes with the main app.
val importer = tasks.register<Sync>("copyOfflineImporter") {
    from("../app/src/main/java") {
        include("run/w10m/app/LocalCatalog.java", "run/w10m/app/PackageImport.java")
    }
    into(layout.buildDirectory.dir("generated/offline"))
}
android {
    namespace = "io.github.janbures.readiness"
    compileSdk = 36
    buildToolsVersion = "36.0.0"
    defaultConfig {
        applicationId = "io.github.janbures.readiness"
        minSdk = 31
        targetSdk = 36
        testInstrumentationRunner = "androidx.test.runner.AndroidJUnitRunner"
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    sourceSets["main"].java.srcDir(layout.buildDirectory.dir("generated/offline").get().asFile)
}
tasks.matching { it.name == "preBuild" }.configureEach { dependsOn(importer) }
dependencies {
    androidTestImplementation("androidx.test:runner:1.6.2")
    androidTestImplementation("androidx.test.ext:junit:1.2.1")
}
