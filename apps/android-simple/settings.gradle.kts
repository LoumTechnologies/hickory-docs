pluginManagement { repositories { google(); mavenCentral(); gradlePluginPortal() } }
dependencyResolutionManagement {
    repositoriesMode.set(RepositoriesMode.FAIL_ON_PROJECT_REPOS)
    repositories { google(); mavenCentral() }
}
rootProject.name = "HickorySimple"
include(":app")
if (providers.gradleProperty("editorJniDir").isPresent) {
    include(":rustEditor")
    project(":rustEditor").projectDir = file("../../crates/hick-editor/android")
}
